/* A scripted console for the host tests (build with SCRATCH_FAKE_OS). Input bytes come
 * from a queue the test fills, output is collected, and the clock moves only when a
 * test or delay() moves it, so timeouts are exact. */

#include "cscratch.h"

#define FAKE_CHARSET_UTF8   0
#define FAKE_CHARSET_CP949  1   /* Korean double-byte code page */
#define FAKE_CHARSET_SINGLE 2   /* one byte per character, like code page 437 */

static unsigned char input[1 << 16];
static size_t input_head = 0, input_tail = 0;
static char output[1 << 20];
static size_t output_size = 0;
static unsigned long int clock_ms = 1000;
static unsigned long int tick_ms = 1;
static unsigned long int delayed_ms = 0;
static int blocked = 0;
static int charset = FAKE_CHARSET_UTF8;

void fake_reset(void)
{
    input_head = input_tail = 0;
    output_size = 0;
    delayed_ms = 0;
    blocked = 0;
}

void fake_input(const char *const bytes, const size_t count)
{
    size_t i;
    for (i = 0; i < count && input_tail < sizeof input; i++)
        input[input_tail++] = (unsigned char)bytes[i];
}

size_t fake_input_left(void)
{
    return input_tail - input_head;
}

const char *fake_output(size_t *const size)
{
    *size = output_size;
    return output;
}

void fake_clear_output(void)
{
    output_size = 0;
}

void fake_advance(const unsigned long int ms)
{
    clock_ms += ms;
}

void fake_set_tick(const unsigned long int ms) /* the clock shows a multiple of this: Windows' ticks every 10 to 16 ms */
{
    tick_ms = ms;
}

int fake_blocked(void)
{
    return blocked;
}

void fake_set_charset(const int which)
{
    charset = which;
}

unsigned long int fake_delayed_ms(void)
{
    return delayed_ms;
}

static int fake_kbhit(void)
{
    return input_head < input_tail;
}

static int fake_getch(void)
{
    if (input_head < input_tail)
        return input[input_head++];
    blocked = 1; /* a real console would wait here */
    return 0;
}

static void fake_write(const char *const bytes, const size_t count)
{
    size_t i;
    for (i = 0; i < count && output_size < sizeof output; i++)
        output[output_size++] = bytes[i];
}

static void fake_delay(unsigned long int ms)
{
    clock_ms += ms;
    delayed_ms += ms;
}

static unsigned long int fake_millis(void)
{
    return clock_ms - clock_ms % tick_ms;
}

static int fake_char_size(int lead_byte)
{
    switch (charset) {
    case FAKE_CHARSET_CP949:
        return lead_byte >= 0x81 && lead_byte <= 0xFE ? 2 : 1;
    case FAKE_CHARSET_SINGLE:
        return 1;
    default:
        return utf8_char_size(lead_byte);
    }
}

static long long int fake_time(void)
{
    return (long long int)(clock_ms / 1000);
}

static void fake_clear(void)
{
}

const struct OS_C_API os = {
    .delay = fake_delay,
    .kbhit = fake_kbhit,
    .getch = fake_getch,
    .itime = fake_time,
    .clear = fake_clear,
    .write = fake_write,
    .millis = fake_millis,
    .char_size = fake_char_size,
    .keys = OS_KEYS_VT100,
    .newline = "\r\n",
    .line_delay_ms = 5,
};
