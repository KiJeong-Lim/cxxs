/* The five board functions of src/cscratch_board.c, for running the board backend on
 * the host in tests/board_test.cpp: a scripted receive queue, a record of what was
 * sent, and a clock that moves only when a test or delay moves it. */

#include <stddef.h>

static unsigned char received[4096];
static unsigned long int received_at[4096]; /* when each byte comes */
static size_t received_head = 0, received_tail = 0;
static char sent[65536];
static size_t sent_size = 0;
static unsigned long int clock_ms = 0, delayed_ms = 0;

void board_test_receive(const char *const bytes, const size_t count, const unsigned long int gap_ms) /* the first byte now */
{
    size_t i;
    for (i = 0; i < count && received_tail < sizeof received; i++) {
        received_at[received_tail] = clock_ms + i * gap_ms;
        received[received_tail++] = (unsigned char)bytes[i];
    }
}

const char *board_test_sent(size_t *const size)
{
    *size = sent_size;
    return sent;
}

void board_test_advance(const unsigned long int ms)
{
    clock_ms += ms;
}

unsigned long int board_test_delayed(void)
{
    return delayed_ms;
}

int board_console_readable(void)
{
    return received_head < received_tail && received_at[received_head] <= clock_ms;
}

int board_console_getc(void)
{
    return board_console_readable() ? received[received_head++] : 0;
}

void board_console_write(const char *const bytes, const size_t count)
{
    size_t i;
    for (i = 0; i < count && sent_size < sizeof sent; i++)
        sent[sent_size++] = bytes[i];
}

void board_delay_ms(unsigned long int ms)
{
    clock_ms += ms;
    delayed_ms += ms;
}

unsigned long int board_millis(void)
{
    return clock_ms;
}
