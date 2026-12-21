#ifndef CSCRATCH_H
#define CSCRATCH_H

#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* How the console reports special keys (OS_C_API.keys). */
#define OS_KEYS_CONIO   0   /* Windows conio: 0x00 or 0xE0, then a key code */
#define OS_KEYS_VT100   1   /* terminals and serial consoles: ESC [ ... sequences */

#ifdef __cplusplus
extern "C" {
#endif

/* Everything the program needs from the machine. One backend defines `os`:
 *   cscratch.c        Windows console (conio), built when _WIN32 is defined
 *   cscratch_posix.c  Linux/macOS terminal, built on __unix__/__APPLE__
 *   cscratch_board.c  a board's serial console, built when SCRATCH_BOARD is defined
 *   tests/fake_os.c   a scripted console for the host tests (SCRATCH_FAKE_OS)
 * Input is read one byte at a time and never has to block: the line editor calls
 * kbhit() first. All console output goes through write(). */
struct OS_C_API {
    void (*delay)(unsigned long int milliseconds);
    int (*kbhit)(void);                         /* nonzero if getch() has a byte ready */
    int (*getch)(void);                         /* the next input byte, 0..255 (waits for one) */
    long long int (*itime)(void);               /* seconds */
    void (*clear)(void);                        /* clear the console */
    void (*write)(const char *bytes, size_t count);
    unsigned long int (*millis)(void);          /* milliseconds from any start; may wrap around */
    int (*char_size)(int lead_byte);            /* bytes in a character that starts with this byte */
    int keys;                                   /* OS_KEYS_CONIO or OS_KEYS_VT100 */
    const char *newline;                        /* "\n", or "\r\n" for a raw serial line */
    unsigned long int line_delay_ms;            /* pause after each SerialPrinter line, 0 for none */
};

extern const struct OS_C_API os;

/* Shared helpers (cscratch.c); they only use `os`. */
size_t int2size_t(int n);
int utf8_char_size(int lead_byte);              /* 1..4; 1 also for bytes that cannot start a character */
void print_and_wait(const char *msg);
void press_any_key(void);

#ifdef __cplusplus
}
#endif

#endif
