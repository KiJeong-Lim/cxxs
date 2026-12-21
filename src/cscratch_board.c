/* Board backend: the console is a serial line (a UART or USB CDC port) to a terminal on
 * the PC, such as the serial monitor of Keil Studio, PuTTY or Tera Term. To use it,
 * define SCRATCH_BOARD when building and provide the five board_* functions below in
 * the board's own code; with a C++ file, declare them extern "C". */

#ifdef SCRATCH_BOARD

#include "cscratch.h"

/* ---- provided by the board's code ---- */
int board_console_readable(void);                          /* nonzero if a received byte is waiting */
int board_console_getc(void);                              /* the next received byte; called only when one waits */
void board_console_write(const char *bytes, size_t count); /* send bytes, waiting while the line is busy */
void board_delay_ms(unsigned long int ms);
unsigned long int board_millis(void);                      /* milliseconds since start; may wrap around */
/* --------------------------------------- */

static int board_kbhit(void)
{
    return board_console_readable();
}

static int board_getch(void)
{
    while (!board_console_readable()) {
    }
    return board_console_getc() & 0xFF;
}

static long long int board_seconds(void)
{
    return (long long int)(board_millis() / 1000UL);
}

static void board_clear(void)
{
    board_console_write("\033[2J\033[H", 7);
}

const struct OS_C_API os = {
    .delay = board_delay_ms,
    .kbhit = board_kbhit,
    .getch = board_getch,
    .itime = board_seconds,
    .clear = board_clear,
    .write = board_console_write,
    .millis = board_millis,
    .char_size = utf8_char_size,
    .keys = OS_KEYS_VT100,
    .newline = "\r\n",      /* a raw serial line does not turn '\n' into "\r\n" */
    .line_delay_ms = 5,     /* lets a slow line or terminal keep up; 0 to turn off */
};

#endif
