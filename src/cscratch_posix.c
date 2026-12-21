/* Linux/macOS terminal backend. A terminal sends the same VT100 bytes as the serial
 * console of a board, so the board's line editor can be tried here without a board. */

#if (defined(__unix__) || defined(__APPLE__)) && !defined(_WIN32) && !defined(SCRATCH_BOARD) && !defined(SCRATCH_FAKE_OS)

#define _POSIX_C_SOURCE 200809L

#include <poll.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "cscratch.h"

static struct termios saved_mode;
static int raw_mode = 0;
static int restore_registered = 0;
static int input_ended = 0;

static void restore_mode(void)
{
    if (raw_mode) {
        tcsetattr(STDIN_FILENO, TCSANOW, &saved_mode);
        raw_mode = 0;
    }
}

/* Byte-at-a-time input without echo, like a serial line: Enter arrives as '\r' and
 * Ctrl+C as a byte. Turned on at the first key read, back off when the program exits. */
static void use_raw_mode(void)
{
    struct termios mode;

    if (raw_mode || !isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &saved_mode) != 0)
        return;
    mode = saved_mode;
    mode.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG);
    mode.c_iflag &= ~(tcflag_t)(ICRNL | IXON);
    mode.c_cc[VMIN] = 1;
    mode.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) != 0)
        return;
    raw_mode = 1;
    if (!restore_registered) {
        atexit(restore_mode);
        restore_registered = 1;
    }
}

static int terminal_kbhit(void)
{
    struct pollfd input = { STDIN_FILENO, POLLIN, 0 };

    if (input_ended)
        return 0;
    use_raw_mode();
    return poll(&input, 1, 0) > 0;
}

static int terminal_getch(void)
{
    unsigned char byte = 0;

    if (input_ended)
        return 0x04;
    use_raw_mode();
    if (read(STDIN_FILENO, &byte, 1) != 1) {
        input_ended = 1;
        return 0x04; /* the end of input reads as Ctrl+D */
    }
    return byte;
}

static void terminal_write(const char *const bytes, const size_t count)
{
    fwrite(bytes, 1, count, stdout);
    fflush(stdout);
}

static void terminal_delay(unsigned long int ms)
{
    struct timespec t;

    t.tv_sec = (time_t)(ms / 1000);
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&t, NULL);
}

static unsigned long int terminal_millis(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long int)t.tv_sec * 1000UL + (unsigned long int)(t.tv_nsec / 1000000L);
}

static long long int terminal_time(void)
{
    return (long long int)time(NULL);
}

static void terminal_clear(void)
{
    terminal_write("\033[2J\033[H", 7);
}

const struct OS_C_API os = {
    .delay = terminal_delay,
    .kbhit = terminal_kbhit,
    .getch = terminal_getch,
    .itime = terminal_time,
    .clear = terminal_clear,
    .write = terminal_write,
    .millis = terminal_millis,
    .char_size = utf8_char_size,
    .keys = OS_KEYS_VT100,
    .newline = "\n",
    .line_delay_ms = 0,
};

#endif
