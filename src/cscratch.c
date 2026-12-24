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

/* ---- Windows console backend (conio) ---- */

#if defined(_WIN32) && !defined(SCRATCH_BOARD) && !defined(SCRATCH_FAKE_OS)

#include <time.h>
#include <windows.h>
#include <conio.h>

static void delay_ms(unsigned long int ms);
static long long int longlongint_time(void);
static void clear_console(void);
static void write_stdout(const char *bytes, size_t count);
static unsigned long int tick_ms(void);
static int console_char_size(int lead_byte);

const struct OS_C_API os = {
    .delay = delay_ms,
    .kbhit = _kbhit,
    .getch = _getch,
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
