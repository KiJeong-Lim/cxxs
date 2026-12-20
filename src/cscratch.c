#include <time.h>
#include <windows.h>
#include <conio.h>
#include "cscratch.h"

static void delay_ms(unsigned long int ms);
static long long int longlongint_time(void);
static void clear_console(void);
static int smart_getch(void);

int special_key_flag = NOT_A_SPECIAL_KEY;

const struct OS_C_API os = {
    .delay = delay_ms,
    .kbhit = _kbhit,
    .getch = smart_getch,
    .itime = longlongint_time,
    .clear = clear_console,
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

size_t int2size_t(int n)
{
    if (n > 0) {
        size_t result = 0;
        while (--n >= 0)
            result++;
        return result;
    }
    else
        return 0;
}

int smart_getch()
{
    const int ch = _getch();
    switch (ch) {
    case 0x00:
    case 0xE0:
        special_key_flag = ch;
        return _getch();
    default:
        special_key_flag = NOT_A_SPECIAL_KEY;
        return ch;
    }
}

void print_and_wait(const char *const msg)
{
    printf("%s\n", msg);
    os.getch();
}

void press_any_key()
{
    print_and_wait("Press any key...");
}

