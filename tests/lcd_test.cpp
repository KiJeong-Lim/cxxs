// Host tests of the LCD printer (src/pprinters.hpp), on the scripted console of
// tests/fake_os.c, whose clock moves only when a test moves it. Run with `make test`.
// A recording display keeps what each cell shows and counts what was sent to it, and
// fails a test that writes outside the display.

#include "io.hpp"
#include "pprinters.hpp"

#include <climits>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
void fake_reset(void);
const char *fake_output(size_t *size);
void fake_clear_output(void);
void fake_advance(unsigned long int ms);
void fake_set_tick(unsigned long int ms);
}

namespace
{
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string &what)
    {
        checks++;
        if (!ok) {
            failures++;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    void checkEqual(const std::string &got, const std::string &expected, const std::string &what)
    {
        check(got == expected, what + "\n  expected: [" + expected + "]\n  got:      [" + got + "]");
    }

    template <int Columns, int Rows>
    class RecordingDisplay {
    public:
        enum : int { COLUMNS = Columns, ROWS = Rows };
        std::vector<std::string> cells;
        int puts;
        int chars;
        bool outside;

        RecordingDisplay()
            : cells(static_cast<std::size_t>(ROWS), std::string(static_cast<std::size_t>(COLUMNS), '?')), puts{ 0 }, chars{ 0 }, outside{ false }
        {
        }
        void put(const int row, const int column, const char *const text, const int size)
        {
            puts++;
            chars += size;
            if (row < 0 || row >= ROWS || column < 0 || size < 1 || column + size > COLUMNS) {
                outside = true;
                return;
            }
            cells[static_cast<std::size_t>(row)].replace(static_cast<std::size_t>(column), static_cast<std::size_t>(size), text, static_cast<std::size_t>(size));
        }
        std::string screen() const // the rows, joined with '/'
        {
            std::string res{ };
            for (std::size_t r = 0; r < cells.size(); r++)
                res += (r == 0 ? "" : "/") + cells[r];
            return res;
        }
        void resetCounts()
        {
            puts = chars = 0;
        }
    };

    typedef RecordingDisplay<16, 2> Lcd1602;

    std::string fixed(const double v, const int decimals)
    {
        char out[64];
        return std::string(out, static_cast<std::size_t>(LcdFormat::fixed(out, v, decimals)));
    }

    std::string integer(const long long int n, const int base)
    {
        char out[80];
        const bool negative = n < 0;
        const unsigned long long int magnitude = negative ? 0ULL - static_cast<unsigned long long int>(n) : static_cast<unsigned long long int>(n);
        return std::string(out, static_cast<std::size_t>(LcdFormat::integer(out, negative, magnitude, base)));
    }

    void testFormats()
    {
        checkEqual(fixed(3.8, 2), "3.80", "two decimals");
        checkEqual(fixed(-12.375, 2), "-12.38", "a negative value rounds away from zero");
        checkEqual(fixed(0.5, 0), "1", "no decimals rounds half up");
        checkEqual(fixed(-0.001, 2), "0.00", "no sign on a value that rounds to zero");
        checkEqual(fixed(99.996, 2), "100.00", "rounding carries into the whole part");
        checkEqual(fixed(1.0 / 3.0, 12), "0.333333333", "at most 9 decimals");
        checkEqual(fixed(7.0, -3), "7", "a negative number of decimals counts as 0");
        checkEqual(fixed(1.0e18, 3), "1000000000000000000", "a large value gives up decimals");
        checkEqual(fixed(-1.0e30, 2), "#", "a value past 19 digits shows as #");
        checkEqual(fixed(0.0, 2), "0.00", "zero");
        checkEqual(fixed(4503599627370497.0, 0), "4503599627370497", "an odd whole number past 2^52 stays as it is");
        checkEqual(fixed(-9007199254740991.0, 0), "-9007199254740991", "so does the largest one");
        checkEqual(fixed(0.49999999999999994, 0), "0", "the last value below one half rounds down");
        const double inf = 1.0e308 * 10.0, nan = inf - inf;
        checkEqual(fixed(inf, 2), "inf", "infinity");
        checkEqual(fixed(-inf, 2), "-inf", "minus infinity");
        checkEqual(fixed(nan, 2), "nan", "not a number");
        checkEqual(integer(0, 10), "0", "zero");
        checkEqual(integer(-255, 16), "-FF", "hexadecimal");
        checkEqual(integer(5, 2), "101", "binary");
        checkEqual(integer(LLONG_MIN, 10), "-9223372036854775808", "the most negative value");
        checkEqual(integer(42, 1), "?", "base 1 is not a base");
        checkEqual(integer(42, 17), "?", "nor is 17");
        char out[80];
        checkEqual(std::string(out, static_cast<std::size_t>(LcdFormat::integer(out, false, ULLONG_MAX, 2))), std::string(64, '1'), "64 binary digits");
    }

    struct NoPut {
        enum : int { COLUMNS = 16, ROWS = 2 };
    };

    struct NoSize {
        void put(int, int, const char *, int)
        {
        }
    };

    struct WrongPut {
        enum : int { COLUMNS = 16, ROWS = 2 };
        void put(const char *)
        {
        }
    };

    struct StaticSize { // sizes as static constexpr members, as an Arduino sketch would write them
        static constexpr int COLUMNS = 16, ROWS = 2;
        int puts;
        void put(int, int, const char *, int)
        {
            puts++;
        }
    };

    void testDisplayCheck()
    {
        check(LcdDisplayCheck<Lcd1602>::OK, "a display with enum sizes and put()");
        check(LcdDisplayCheck<StaticSize>::OK, "a display with static constexpr sizes");
        check(LcdDisplayCheck<ConsoleLcd<8, 1>>::OK, "ConsoleLcd is a display");
        check(!LcdDisplayCheck<NoPut>::OK, "no put(): not a display");
        check(!LcdDisplayCheck<NoSize>::OK, "no COLUMNS and ROWS: not a display");
        check(!LcdDisplayCheck<WrongPut>::OK, "a put() with other arguments: not a display");
        check(!LcdDisplayCheck<int>::OK, "int is not a display");
        check(LcdDisplaySize<StaticSize>::COLUMNS == 16 && LcdDisplaySize<StaticSize>::ROWS == 2, "a display's size");
        check(LcdDisplaySize<NoPut>::COLUMNS == 1 && LcdDisplaySize<NoPut>::ROWS == 1, "1 x 1 for a type that is not a display, so only the static_assert speaks");

        StaticSize display{ 0 };
        LcdScreen<StaticSize> screen{ display };
        {
            LcdPrinter<StaticSize> lcd{ screen };
            lcd.println("HELLO");
        }
        check(display.puts == 2, "a display with static constexpr sizes gets the frame, a row at a time");
    }

    void testSections()
    {
        Lcd1602 d16{ };
        RecordingDisplay<20, 4> d20{ };
        RecordingDisplay<3, 1> d3{ };
        const LcdScreen<Lcd1602> two{ d16, 2 }, none{ d16, 0 };
        const LcdScreen<RecordingDisplay<20, 4>> three{ d20, 3 };
        const LcdScreen<RecordingDisplay<3, 1>> many{ d3, 8 };

        check(two.sectionStart(0) == 0 && two.sectionStart(1) == 8 && two.sectionStart(2) == 16, "16 columns in 2 sections: 8 + 8");
        check(three.sectionStart(1) == 6 && three.sectionStart(2) == 13 && three.sectionStart(3) == 20, "20 columns in 3 sections: 6 + 7 + 7");
        check(many.sections() == 3, "no more sections than columns");
        check(none.sections() == 1, "at least one section");
        check(sizeof(LcdScreen<Lcd1602>) < sizeof(LcdScreen<RecordingDisplay<20, 4>>), "a screen's buffer has its display's size");
        check(sizeof(LcdPrinter<Lcd1602, 4>) < sizeof(LcdPrinter<Lcd1602, 8>), "a printer's buffer has LINES rows");
    }

    void testLayout()
    {
        Lcd1602 d{ };
        LcdScreen<Lcd1602> screen{ d, 2 };

        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("> SYSTEM");
            lcd.println(" ONLINE");
            lcd.println("VERSION");
            lcd.print("= ");
            lcd.println(2.0);
        }
        checkEqual(d.screen(), "> SYSTEM ONLINE /VERSION = 2.00  ", "MeCapstone's greeting, one item a section");
        check(d.puts == 2 && d.chars == 32, "the first frame writes every cell, a row at a time");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("ALL CELLS ARE RECOGNIZED");
        }
        checkEqual(d.screen(), "ALL CELLS ARE   /RECOGNIZED      ", "a long item wraps at spaces");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("ABCDEFGHIJ");
            lcd.println("x");
            lcd.println("y");
        }
        checkEqual(d.screen(), "ABCDEFGHIJ      /x       y       ", "an item wider than its section takes the next one");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("a");
            lcd.println("0123456789");
        }
        checkEqual(d.screen(), "a               /0123456789      ", "one that does not fit in the rest of the row starts the next row");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("ABCDEFGHIJKLMNOPQRSTU");
        }
        checkEqual(d.screen(), "ABCDEFGHIJKLMNOP/QRSTU           ", "a word wider than the row breaks at its edge");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("x");
            lcd.newline();
            lcd.println("y\nz");
        }
        checkEqual(d.screen(), "x               /y       z       ", "newline() leaves a section blank; '\\n' ends an item");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print("left over");
        }
        checkEqual(d.screen(), "left over       /                ", "the destructor ends the last item");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print(static_cast<const char *>(nullptr));
            lcd.print('\x01');
        }
        checkEqual(d.screen(), std::string("(null)\x01         /                "), "a null text, and a custom character");
        check(!d.outside, "nothing written outside the display");
    }

    // Written once, for every display: an LcdPrinter of any display is an LcdPrinterBase.
    void printStatus(LcdPrinterBase &lcd, const double volts)
    {
        lcd.print("B1=");
        lcd.println(volts);
        lcd.println("OK");
        lcd.print("I=");
        lcd.println(-12.3456, 3);
    }

    void testSharedPrinting()
    {
        Lcd1602 small{ };
        RecordingDisplay<20, 4> large{ };
        LcdScreen<Lcd1602> small_screen{ small, 2 };
        LcdScreen<RecordingDisplay<20, 4>> large_screen{ large, 2 };

        {
            LcdPrinter<Lcd1602> lcd{ small_screen };
            printStatus(lcd, 3.8);
        }
        {
            LcdPrinter<RecordingDisplay<20, 4>> lcd{ large_screen };
            printStatus(lcd, 3.8);
        }
        checkEqual(small.screen(), "B1=3.80 OK      /I=-12.35        ", "code that takes an LcdPrinterBase & prints on a 16x2 LCD");
        checkEqual(large.screen(), "B1=3.80   OK        /I=-12.346           /                    /                    ", "and the same code on a 20x4 LCD");
    }

    void testNumbers()
    {
        Lcd1602 d{ };
        LcdScreen<Lcd1602> screen{ d, 2 };

        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print("I=");
            lcd.println(-12.3456, 3);  // 9 characters: 2 decimals fit the 8 of a section
            lcd.print("V=");
            lcd.println(3.8125, 4);    // 8 characters already
        }
        checkEqual(d.screen(), "I=-12.35V=3.8125/                ", "a number gives up decimals to fit its section");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print("SOC ");
            lcd.print(100.0);
            lcd.println("%");          // "SOC 100.00%" -> "SOC 100%"
            lcd.print(1234567.5, 1);
            lcd.println(" mAh");       // does not fit even as "1234568 mAh": keeps its decimal
        }
        checkEqual(d.screen(), "SOC 100%        /1234567.5 mAh   ", "decimals go first; what still does not fit keeps them all");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print("N=");
            lcd.println(123456789);    // an integer is never shortened
            lcd.print(255, 16);
            lcd.print(" ");
            lcd.println(5, 2);
        }
        checkEqual(d.screen(), "N=123456789     /FF 101          ", "integers keep every digit, in any base");
        check(!d.outside, "nothing written outside the display");
    }

    void testPages()
    {
        Lcd1602 d{ };
        LcdScreen<Lcd1602> screen{ d, 2, 2000 };
        const auto frame = [&](const char *const last) {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("B1=3.80");
            lcd.println(" 75.00%");
            lcd.println("B2=3.79");
            lcd.println(" 74.00%");
            lcd.println(last);
        };

        fake_reset();
        frame("I=1.23");
        checkEqual(d.screen(), "B1=3.80  75.00% /B2=3.79  74.00% ", "five items in two rows: the first page");
        check(screen.page() == 0 && screen.pages() == 2, "page 1 of 2");
        fake_advance(1999);
        frame("I=1.23");
        check(screen.page() == 0, "a page stays up for page_ms");
        fake_advance(1);
        frame("I=1.23");
        checkEqual(d.screen(), "I=1.23          /                ", "then the next page");
        fake_advance(5000);
        frame("I=1.23");
        check(screen.page() == 0, "one page a frame, round and round, however long it was");
        fake_advance(2000);
        frame("I=1.24");
        checkEqual(d.screen(), "I=1.24          /                ", "the second page again");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("ONE PAGE");
        }
        check(screen.page() == 0 && screen.pages() == 1, "a frame that fits starts over at its first page");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            for (int i = 0; i < 100; i++)
                lcd.println(i);
        }
        check(screen.pages() == LcdPrinter<Lcd1602>::MAX_LINES / 2, "items past LINES rows are dropped (two screenfuls by default)");
        {
            LcdPrinter<Lcd1602, 8> lcd{ screen };
            for (int i = 0; i < 100; i++)
                lcd.println(i);
        }
        check(screen.pages() == 4, "LINES = 8 makes four pages of a 16x2 display");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            for (int i = 0; i < 1000; i++)
                lcd.print('z');
        }
        checkEqual(d.screen().substr(0, 16), "zzzzzzzzzzzzzzzz", "an item past MAX_ITEM characters is cut");
        check(screen.pages() == ((LcdPrinter<Lcd1602>::MAX_ITEM + 15) / 16 + 1) / 2, "and wraps over the rows it fills");
        check(!d.outside, "nothing written outside the display");
    }

    void testDifferences()
    {
        Lcd1602 d{ };
        LcdScreen<Lcd1602> screen{ d, 2 };
        const auto frame = [&](const double volts) {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print("B1=");
            lcd.println(volts);
            lcd.println(" 75.00%");
        };

        frame(3.81);
        d.resetCounts();
        frame(3.81);
        check(d.puts == 0 && d.chars == 0, "the same frame again sends nothing");
        frame(3.82);
        check(d.puts == 1 && d.chars == 1, "one digit changes: one cell is sent");
        checkEqual(d.screen(), "B1=3.82  75.00% /                ", "and the display shows the new value");
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.print("B1=");
            lcd.println(3.82);
            lcd.show();
            checkEqual(d.screen(), "B1=3.82         /                ", "show() presents the frame so far");
            lcd.println(" 75.00%");
        }
        checkEqual(d.screen(), "B1=3.82  75.00% /                ", "and the destructor what came after");
        d.cells[0] = std::string(16, '?');
        screen.redraw();
        d.resetCounts();
        frame(3.82);
        check(d.chars == 32 && d.screen() == "B1=3.82  75.00% /                ", "redraw() sends every cell again");
    }

    struct FailingDisplay { // put() throws while it is broken
        enum : int { COLUMNS = 16, ROWS = 2 };
        Lcd1602 lcd;
        bool broken;
        void put(const int row, const int column, const char *const text, const int size)
        {
            if (broken)
                throw std::runtime_error{ "the display does not answer" };
            lcd.put(row, column, text, size);
        }
    };

    void testFailingDisplay()
    {
        FailingDisplay d{ Lcd1602{ }, false };
        LcdScreen<FailingDisplay> screen{ d };
        const auto frame = [&](const double volts) {
            LcdPrinter<FailingDisplay> lcd{ screen };
            lcd.print("B1=");
            lcd.println(volts);
            lcd.show(); // here and not in the destructor, so that an exception can get out
        };
        bool threw = false;

        frame(3.81);
        d.broken = true;
        try {
            frame(3.92);
        }
        catch (const std::runtime_error &) {
            threw = true;
        }
        check(threw && d.lcd.screen() == "B1=3.81         /                ", "show() lets the exception of a broken display out");
        d.broken = false;
        frame(3.92);
        checkEqual(d.lcd.screen(), "B1=3.92         /                ", "the next frame shows what the broken display missed");
    }

    struct RestartingDisplay { // without exceptions: put() starts a display that was lost again, and asks for a whole frame
        enum : int { COLUMNS = 16, ROWS = 2 };
        Lcd1602 lcd;
        LcdScreen<RestartingDisplay> *screen;
        bool lost;
        void put(const int row, const int column, const char *const text, const int size)
        {
            if (lost) {
                lost = false;
                lcd = Lcd1602{ };
                screen->redraw();
            }
            else
                lcd.put(row, column, text, size);
        }
    };

    void testRestartingDisplay()
    {
        RestartingDisplay d{ Lcd1602{ }, nullptr, false };
        LcdScreen<RestartingDisplay> screen{ d };
        const auto frame = [&](const double volts) {
            LcdPrinter<RestartingDisplay> lcd{ screen };
            lcd.print("B1=");
            lcd.println(volts);
            lcd.println("ONLINE");
        };

        d.screen = &screen;
        frame(3.81);
        checkEqual(d.lcd.screen(), "B1=3.81 ONLINE  /                ", "the display before it is lost");
        d.lost = true;
        frame(3.82);
        frame(3.82);
        checkEqual(d.lcd.screen(), "B1=3.82 ONLINE  /                ", "a redraw() from put() makes the next frame whole");
        const int chars = d.lcd.chars;
        frame(3.82);
        check(d.lcd.chars == chars, "and only that one");
    }

    void testConsole()
    {
        ConsoleLcd<8, 1> lcd{ };
        LcdScreen<ConsoleLcd<8, 1>> screen{ lcd, 1 };
        size_t size = 0;

        {
            LcdPrinter<ConsoleLcd<8, 1>> printer{ screen };
            printer.print("HI");
            printer.print('\x02');
        }
        fake_clear_output();
        lcd.draw();
        const char *const out = fake_output(&size);
        checkEqual(std::string(out, size), "+--------+\r\n|HI*     |\r\n+--------+\r\n", "ConsoleLcd draws a frame; custom characters show as *");
        check(lcd.sent() == 8, "ConsoleLcd counts what it was sent");

        fake_clear_output();
        test::lcd();
        const char *const shown = fake_output(&size);
        const std::string demo(shown, size);
        check(demo.find("|> SYSTEM ONLINE |\r\n|VERSION = 2.00  |") != std::string::npos
              && demo.find("|ALL CELLS ARE   |\r\n|RECOGNIZED      |") != std::string::npos
              && demo.find("|I=-12.35        |") != std::string::npos
              && demo.find("(1 character sent to the display)") != std::string::npos
              && demo.find("|I=-12.346           |") != std::string::npos, "menu #6 shows MeCapstone's screens:\n" + demo);

        bool same = true; // on a coarse clock, whenever it ticks
        fake_set_tick(16);
        for (int phase = 0; phase < 16; phase++) {
            fake_clear_output();
            test::lcd();
            const char *const again = fake_output(&size);
            same = same && std::string(again, size) == demo;
            fake_advance(1);
        }
        fake_set_tick(1);
        check(same, "menu #6 turns its pages on a clock that ticks every 16 ms, too");
    }

    // Random frames on displays of many sizes: nothing may be written outside the display,
    // and sending only the changed cells must leave the display just as sending every cell.
    struct Op {
        int kind; // 0 text, 1 double, 2 integer, 3 newline
        std::string text;
        double value;
        long long int integer;
        int format;
    };

    struct Tally {
        int frames;
        int same;
        bool outside;
    };

    void applyOps(LcdPrinterBase &lcd, const std::vector<Op> &ops)
    {
        for (const Op &op : ops)
            switch (op.kind) {
            case 0:
                lcd.print(op.text.c_str());
                break;
            case 1:
                lcd.print(op.value, op.format);
                break;
            case 2:
                lcd.print(op.integer, op.format);
                break;
            default:
                lcd.newline();
            }
    }

    template <int Columns, int Rows>
    void randomFrames(std::mt19937 &rng, Tally &tally)
    {
        typedef RecordingDisplay<Columns, Rows> Display;

        for (int round = 0; round < 25; round++) {
            const int sections = 1 + static_cast<int>(rng() % 8);
            Display sparing{ }, full{ };
            LcdScreen<Display> a{ sparing, sections, 500 }, b{ full, sections, 500 };

            for (int f = 0; f < 12; f++) {
                std::vector<Op> ops{ };
                const int count = static_cast<int>(rng() % 14);
                for (int i = 0; i < count; i++) {
                    Op op{ static_cast<int>(rng() % 4), std::string{ }, 0.0, 0, 0 };
                    if (op.kind == 0) {
                        const int size = static_cast<int>(rng() % 30);
                        for (int c = 0; c < size; c++)
                            op.text += (rng() % 4 == 0 ? ' ' : static_cast<char>('A' + rng() % 26));
                    }
                    op.value = (static_cast<double>(rng() % 2000000) - 1000000.0) / static_cast<double>(1 + rng() % 1000);
                    op.integer = static_cast<long long int>(rng()) - 2147483648LL;
                    op.format = (op.kind == 2 ? static_cast<int>(2 + rng() % 15) : static_cast<int>(rng() % 6));
                    ops.push_back(op);
                }
                {
                    LcdPrinter<Display> lcd{ a };
                    applyOps(lcd, ops);
                }
                {
                    LcdPrinter<Display> lcd{ b };
                    b.redraw();
                    applyOps(lcd, ops);
                }
                tally.frames++;
                tally.same += (sparing.screen() == full.screen() && a.page() == b.page()) ? 1 : 0;
                tally.outside = tally.outside || sparing.outside || full.outside;
                fake_advance(rng() % 1000);
            }
        }
    }

    void testRandomFrames()
    {
        std::mt19937 rng{ 20261221u };
        Tally tally{ 0, 0, false };

        randomFrames<1, 1>(rng, tally);
        randomFrames<2, 1>(rng, tally);
        randomFrames<3, 2>(rng, tally);
        randomFrames<5, 1>(rng, tally);
        randomFrames<7, 3>(rng, tally);
        randomFrames<8, 2>(rng, tally);
        randomFrames<13, 4>(rng, tally);
        randomFrames<16, 1>(rng, tally);
        randomFrames<16, 2>(rng, tally);
        randomFrames<16, 4>(rng, tally);
        randomFrames<20, 4>(rng, tally);
        randomFrames<24, 2>(rng, tally);
        randomFrames<40, 4>(rng, tally);
        check(tally.frames == tally.same, "sending only the changed cells shows the same as sending all of them");
        check(!tally.outside, "no random frame writes outside its display");
        std::printf("lcd_test: %d random frames on displays of 13 sizes\n", tally.frames);
    }
}

int main()
{
    testFormats();
    testDisplayCheck();
    testSections();
    testLayout();
    testSharedPrinting();
    testNumbers();
    testPages();
    testDifferences();
    testFailingDisplay();
    testRestartingDisplay();
    testConsole();
    testRandomFrames();
    std::printf("lcd_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
