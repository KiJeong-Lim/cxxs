#include "cscratch.h"

/* ---- Shared helpers: only use `os`, so they work with every backend. ---- */

size_t int2size_t(int n)
{
    return n > 0 ? (size_t)n : 0;
}

int utf8_char_size(int lead_byte)
{
    if (lead_byte >= 0xC2 && lead_byte <= 0xDF)
        return 2;
    if (lead_byte >= 0xE0 && lead_byte <= 0xEF)
        return 3;
    if (lead_byte >= 0xF0 && lead_byte <= 0xF4)
        return 4;
    return 1;
}

void print_and_wait(const char *const msg)
{
    int waited;

    os.write(msg, strlen(msg));
    os.write(os.newline, strlen(os.newline));
    os.getch();
    for (waited = 0; waited < 50; waited += 5) { /* the rest of a multi-byte key, such as an arrow, which a serial line brings byte by byte */
        while (os.kbhit())
            os.getch();
        os.delay(5);
    }
}

void press_any_key()
{
    print_and_wait("Press any key...");
}

/* ---- Windows console backend ---- */

#if defined(_WIN32) && !defined(SCRATCH_BOARD) && !defined(SCRATCH_FAKE_OS)

#include <time.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_INPUT /* older headers lack it */
#define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200
#endif

static void delay_ms(unsigned long int ms);
static int console_kbhit(void);
static int console_getch(void);
static long long int longlongint_time(void);
static void clear_console(void);
static void write_stdout(const char *bytes, size_t count);
static unsigned long int tick_ms(void);
static int console_char_size(int lead_byte);

const struct OS_C_API os = {
    .delay = delay_ms,
    .kbhit = console_kbhit,
    .getch = console_getch,
    .itime = longlongint_time,
    .clear = clear_console,
    .write = write_stdout,
    .millis = tick_ms,
    .char_size = console_char_size,
    .keys = OS_KEYS_CONIO,
    .newline = "\n",
    .line_delay_ms = 0,
};

void delay_ms(unsigned long int ms)
{
    Sleep(ms);
}

/* Keys are read as the console's own events, and handed out as the bytes that conio would
 * give. conio itself can lose Hangul typed with an input method: its _getch() reads a
 * syllable as two bytes, but its _kbhit() only looks for events, and the second byte is
 * not one, so a loop that polls may never see it. */
static HANDLE console = INVALID_HANDLE_VALUE; /* its input, also when stdin is a file or a pipe */
static DWORD console_mode;                    /* as it was before the first key */
static int console_ended = 0;                 /* there is no console, or it has gone away */
static WCHAR high_surrogate = 0;              /* the first half of a character that takes two events */
static char key[8];                           /* the last key: its bytes from key_next on are still to be read, */
static int key_size = 0, key_next = 0;
static int key_repeats = 0;                   /* and then all of them again, so many times */

static void restore_console(void)
{
    SetConsoleMode(console, console_mode);
}

/* While keys are read, Ctrl+C is a key, as on a serial line, and does not end the program,
 * and an arrow is a key and not an escape sequence. Every read makes sure of it, as other
 * programs in the console can change its mode. When this one exits, it is back as it was. */
static void use_console(void)
{
    const DWORD unwanted = ENABLE_PROCESSED_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT;
    DWORD mode = 0;

    if (console_ended)
        return;
    if (console == INVALID_HANDLE_VALUE) {
        console = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (GetConsoleMode(console, &console_mode))
            atexit(restore_console);
    }
    if (GetConsoleMode(console, &mode) && (mode & unwanted))
        SetConsoleMode(console, mode & ~unwanted);
}

static int conio_code(const WORD virtual_key) /* of a key that types nothing; 0 if it has none, as Shift and Ctrl */
{
    static const unsigned char codes[][2] = {
        { VK_HOME, 71 }, { VK_UP, 72 }, { VK_PRIOR, 73 }, { VK_LEFT, 75 }, { VK_CLEAR, 76 }, { VK_RIGHT, 77 }, { VK_END, 79 },
        { VK_DOWN, 80 }, { VK_NEXT, 81 }, { VK_INSERT, 82 }, { VK_DELETE, 83 }, { VK_F11, 133 }, { VK_F12, 134 },
    };
    size_t i;

    if (virtual_key >= VK_F1 && virtual_key <= VK_F10)
        return 59 + (virtual_key - VK_F1);
    for (i = 0; i < sizeof codes / sizeof codes[0]; i++)
        if (codes[i][0] == virtual_key)
            return codes[i][1];
    return 0;
}

/* With Alt held, the digits on the keypad give the number of a character, which comes when
 * Alt is let go. The console pastes characters that the keyboard lacks in the same way. */
static void take_key(const KEY_EVENT_RECORD *const event)
{
    const WCHAR unit = event->uChar.UnicodeChar; /* of UTF-16, 0 if the key types nothing */
    const int alt = (event->dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
    const int keypad = (event->dwControlKeyState & ENHANCED_KEY) == 0; /* and not the arrows beside it */

    if (!event->bKeyDown && event->wVirtualKeyCode != VK_MENU)
        return;
    if (unit >= 0xD800 && unit <= 0xDBFF) {
        high_surrogate = unit;
        return;
    }
    if (unit != 0) {
        WCHAR text[2];
        int units = 0;

        if (high_surrogate != 0 && unit >= 0xDC00 && unit <= 0xDFFF)
            text[units++] = high_surrogate;
        text[units++] = unit;
        high_surrogate = 0;
        key_size = WideCharToMultiByte(GetConsoleCP(), 0, text, units, key, (int)sizeof key, NULL, NULL);
    }
    else {
        const int code = alt && keypad ? 0 : conio_code(event->wVirtualKeyCode);

        if (code == 0)
            return;
        key[0] = 0x00;
        key[1] = (char)code;
        key_size = 2;
    }
    key_next = 0;
    key_repeats = event->wRepeatCount > 1 ? event->wRepeatCount - 1 : 0; /* a key held down */
}

static void take_event(void) /* waits for one if there is none */
{
    INPUT_RECORD event;
    DWORD count = 0;

    if (!ReadConsoleInputW(console, &event, 1, &count) || count == 0) { /* the end of input reads as Ctrl+C */
        console_ended = 1;
        key[0] = 0x03;
        key_size = 1;
        key_next = key_repeats = 0;
    }
    else if (event.EventType == KEY_EVENT)
        take_key(&event.Event.KeyEvent);
}

static int has_byte(void)
{
    if (key_next == key_size && key_repeats > 0) {
        key_repeats--;
        key_next = 0;
    }
    return key_next < key_size;
}

int console_kbhit(void)
{
    DWORD events = 0;

    use_console();
    while (!has_byte()) {
        if (console_ended || (GetNumberOfConsoleInputEvents(console, &events) && events == 0))
            return 0;
        take_event();
    }
    return 1;
}

int console_getch(void)
{
    use_console();
    while (!has_byte()) {
        if (console_ended)
            return 0x03;
        take_event();
    }
    return (unsigned char)key[key_next++];
}

long long int longlongint_time()
{
    return (long long int)time(NULL);
}

void clear_console()
{
    system("cls");
}

void write_stdout(const char *const bytes, const size_t count)
{
    fwrite(bytes, 1, count, stdout);
    fflush(stdout);
}

unsigned long int tick_ms()
{
    return (unsigned long int)GetTickCount();
}

/* Characters arrive in the console's code page; in a double-byte code page such as
 * 949 (Korean), a lead byte is followed by one more byte. Code page 65001 is UTF-8. */
int console_char_size(int lead_byte)
{
    const UINT code_page = GetConsoleCP();

    if (code_page == CP_UTF8)
        return utf8_char_size(lead_byte);
    return IsDBCSLeadByteEx(code_page, (BYTE)lead_byte) ? 2 : 1;
}

#endif
