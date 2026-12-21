// Host tests of the LCD printer (src/pprinters.hpp), on the scripted console of
// tests/fake_os.c, whose clock moves only when a test moves it. Run with `make test`.
// A recording display keeps what each cell shows and counts what was sent to it, and
// fails a test that writes outside the display.

#include "io.hpp"
#include "pprinters.hpp"

#include <climits>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

extern "C" {
void fake_reset(void);
const char *fake_output(size_t *size);
void fake_clear_output(void);
void fake_advance(unsigned long int ms);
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

    class RecordingDisplay : public CharDisplay {
    public:
        int width;
        int height;
        std::vector<std::string> cells;
        int puts;
        int chars;
        bool outside;

        RecordingDisplay(const int width, const int height)
            : width{ width }, height{ height }, cells(static_cast<std::size_t>(height), std::string(static_cast<std::size_t>(width), '?')), puts{ 0 }, chars{ 0 }, outside{ false }
        {
        }
        int columns() const override
        {
            return width;
        }
        int rows() const override
        {
            return height;
        }
        void put(const int row, const int column, const char *const text, const int size) override
        {
            puts++;
            chars += size;
            if (row < 0 || row >= height || column < 0 || size < 1 || column + size > width) {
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

    std::string fixed(const double v, const int decimals)
    {
        char out[64];
        return std::string(out, static_cast<std::size_t>(LcdPrinter::formatFixed(out, v, decimals)));
    }

    std::string integer(const long long int n, const int base)
    {
        char out[80];
        const bool negative = n < 0;
        const unsigned long long int magnitude = negative ? 0ULL - static_cast<unsigned long long int>(n) : static_cast<unsigned long long int>(n);
        return std::string(out, static_cast<std::size_t>(LcdPrinter::formatInteger(out, negative, magnitude, base)));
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
        checkEqual(std::string(out, static_cast<std::size_t>(LcdPrinter::formatInteger(out, false, ULLONG_MAX, 2))), std::string(64, '1'), "64 binary digits");
    }

    void testSections()
    {
        RecordingDisplay d16{ 16, 2 }, d20{ 20, 4 }, d3{ 3, 1 }, huge{ 100, 9 };
        const LcdScreen two{ d16, 2 }, three{ d20, 3 }, many{ d3, 8 }, none{ d16, 0 }, clamped{ huge, 2 };

        check(two.sectionStart(0) == 0 && two.sectionStart(1) == 8 && two.sectionStart(2) == 16, "16 columns in 2 sections: 8 + 8");
        check(three.sectionStart(1) == 6 && three.sectionStart(2) == 13 && three.sectionStart(3) == 20, "20 columns in 3 sections: 6 + 7 + 7");
        check(many.sections() == 3, "no more sections than columns");
        check(none.sections() == 1, "at least one section");
        check(clamped.columns() == LcdScreen::MAX_COLUMNS && clamped.rows() == LcdScreen::MAX_ROWS, "a display larger than the limits is used up to them");
    }

    void testLayout()
    {
        RecordingDisplay d{ 16, 2 };
        LcdScreen screen{ d, 2 };

        {
            LcdPrinter lcd{ screen };
            lcd.println("> SYSTEM");
            lcd.println(" ONLINE");
            lcd.println("VERSION");
            lcd.print("= ");
            lcd.println(2.0);
        }
        checkEqual(d.screen(), "> SYSTEM ONLINE /VERSION = 2.00  ", "MeCapstone's greeting, one item a section");
        check(d.puts == 2 && d.chars == 32, "the first frame writes every cell, a row at a time");
        {
            LcdPrinter lcd{ screen };
            lcd.println("ALL CELLS ARE RECOGNIZED");
        }
        checkEqual(d.screen(), "ALL CELLS ARE   /RECOGNIZED      ", "a long item wraps at spaces");
        {
            LcdPrinter lcd{ screen };
            lcd.println("ABCDEFGHIJ");
            lcd.println("x");
            lcd.println("y");
        }
        checkEqual(d.screen(), "ABCDEFGHIJ      /x       y       ", "an item wider than its section takes the next one");
        {
            LcdPrinter lcd{ screen };
            lcd.println("a");
            lcd.println("0123456789");
        }
        checkEqual(d.screen(), "a               /0123456789      ", "one that does not fit in the rest of the row starts the next row");
        {
            LcdPrinter lcd{ screen };
            lcd.println("ABCDEFGHIJKLMNOPQRSTU");
        }
        checkEqual(d.screen(), "ABCDEFGHIJKLMNOP/QRSTU           ", "a word wider than the row breaks at its edge");
        {
            LcdPrinter lcd{ screen };
            lcd.println("x");
            lcd.newline();
            lcd.println("y\nz");
        }
        checkEqual(d.screen(), "x               /y       z       ", "newline() leaves a section blank; '\\n' ends an item");
        {
            LcdPrinter lcd{ screen };
            lcd.print("left over");
        }
        checkEqual(d.screen(), "left over       /                ", "the destructor ends the last item");
        {
            LcdPrinter lcd{ screen };
            lcd.print(static_cast<const char *>(nullptr));
            lcd.print('\x01');
        }
        checkEqual(d.screen(), std::string("(null)\x01         /                "), "a null text, and a custom character");
        check(!d.outside, "nothing written outside the display");
    }

    void testNumbers()
    {
        RecordingDisplay d{ 16, 2 };
        LcdScreen screen{ d, 2 };

        {
            LcdPrinter lcd{ screen };
            lcd.print("I=");
            lcd.println(-12.3456, 3);  // 9 characters: 2 decimals fit the 8 of a section
            lcd.print("V=");
            lcd.println(3.8125, 4);    // 8 characters already
        }
        checkEqual(d.screen(), "I=-12.35V=3.8125/                ", "a number gives up decimals to fit its section");
        {
            LcdPrinter lcd{ screen };
            lcd.print("SOC ");
            lcd.print(100.0);
            lcd.println("%");          // "SOC 100.00%" -> "SOC 100%"
            lcd.print(1234567.5, 1);
            lcd.println(" mAh");       // does not fit even as "1234568 mAh": keeps its decimal
        }
        checkEqual(d.screen(), "SOC 100%        /1234567.5 mAh   ", "decimals go first; what still does not fit keeps them all");
        {
            LcdPrinter lcd{ screen };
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
        RecordingDisplay d{ 16, 2 };
        LcdScreen screen{ d, 2, 2000 };
        const auto frame = [&](const char *const last) {
            LcdPrinter lcd{ screen };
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
        d.resetCounts();
        fake_advance(2000);
        frame("I=1.24");
        checkEqual(d.screen(), "I=1.24          /                ", "the second page again");
        {
            LcdPrinter lcd{ screen };
            lcd.println("ONE PAGE");
        }
        check(screen.page() == 0 && screen.pages() == 1, "a frame that fits starts over at its first page");
        {
            LcdPrinter lcd{ screen };
            for (int i = 0; i < 100; i++)
                lcd.println(i);
        }
        check(screen.pages() == LcdPrinter::MAX_LINES / 2, "items past MAX_LINES lines are dropped");
        {
            LcdPrinter lcd{ screen };
            for (int i = 0; i < 1000; i++)
                lcd.print('z');
        }
        checkEqual(d.screen().substr(0, 16), "zzzzzzzzzzzzzzzz", "an item past MAX_ITEM characters is cut");
        check(screen.pages() == ((LcdPrinter::MAX_ITEM + 15) / 16 + 1) / 2, "and wraps over the rows it fills");
        check(!d.outside, "nothing written outside the display");
    }

    void testDifferences()
    {
        RecordingDisplay d{ 16, 2 };
        LcdScreen screen{ d, 2 };
        const auto frame = [&](const double volts) {
            LcdPrinter lcd{ screen };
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
            LcdPrinter lcd{ screen };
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

    void testConsole()
    {
        ConsoleLcd lcd{ 8, 1 };
        LcdScreen screen{ lcd, 1 };
        size_t size = 0;

        {
            LcdPrinter printer{ screen };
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
    }

    // Random frames on random displays: nothing may be written outside the display, and
    // sending only the changed cells must leave the display just as sending every cell.
    void testRandomFrames()
    {
        struct Op {
            int kind; // 0 text, 1 double, 2 integer, 3 newline
            std::string text;
            double value;
            long long int integer;
            int format;
        };
        std::mt19937 rng{ 20261221u };
        int frames = 0, same = 0;
        bool outside = false;

        for (int round = 0; round < 300; round++) {
            const int width = 1 + static_cast<int>(rng() % 40), height = 1 + static_cast<int>(rng() % 4);
            const int sections = 1 + static_cast<int>(rng() % 8);
            RecordingDisplay sparing{ width, height }, full{ width, height };
            LcdScreen a{ sparing, sections, 500 }, b{ full, sections, 500 };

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
                for (int which = 0; which < 2; which++) {
                    LcdPrinter lcd{ which == 0 ? a : b };
                    if (which == 1)
                        b.redraw();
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
                frames++;
                same += (sparing.screen() == full.screen() && a.page() == b.page()) ? 1 : 0;
                outside = outside || sparing.outside || full.outside;
                fake_advance(rng() % 1000);
            }
        }
        check(frames == same, "sending only the changed cells shows the same as sending all of them");
        check(!outside, "no random frame writes outside its display");
        std::printf("lcd_test: %d random frames on random displays\n", frames);
    }
}

int main()
{
    testFormats();
    testSections();
    testLayout();
    testNumbers();
    testPages();
    testDifferences();
    testConsole();
    testRandomFrames();
    std::printf("lcd_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
