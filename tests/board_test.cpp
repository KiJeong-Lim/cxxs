// Runs the board backend (src/cscratch_board.c, built with SCRATCH_BOARD) on the host:
// the line editor and SerialPrinter talk only to the five board functions, here the
// scripted ones in fake_board.c. Run with `make test`.

#include "io.hpp"
#include "pprinters.hpp"

#include <cstdio>
#include <string>

extern "C" {
void board_test_receive(const char *bytes, size_t count, unsigned long int gap_ms);
const char *board_test_sent(size_t *size);
void board_test_advance(unsigned long int ms);
unsigned long int board_test_delayed(void);
}

namespace
{
    std::string line;
    bool cancelled = false;
    int failures = 0;

    void capture(const char *const text)
    {
        if (text == nullptr)
            cancelled = true;
        else
            line = text;
    }

    void check(const bool ok, const char *const what)
    {
        if (!ok) {
            failures++;
            std::printf("FAIL: %s\n", what);
        }
    }

    std::string sent()
    {
        size_t size = 0;
        const char *const bytes = board_test_sent(&size);
        return std::string(bytes, size);
    }
}

int main()
{
    IO console{ }; // the board backend's own key style (VT100)
    const char keys[] = "abcd\x1b[D\x1b[D\x1b[D\x1b[3~\r";

    console.setPrompt(capture);
    board_test_receive(keys, sizeof keys - 1, 0);
    for (int i = 0; i < 64; i++)
        console.runPrompt();
    check(line == "acd", "a line edited through the board backend");
    check(sent().find("\r\n") != std::string::npos, "the board ends lines with \\r\\n");

    scratch::sout << "temp=" << 25;
    const std::string out = sent();
    check(out.size() >= 15 && out.compare(out.size() - 15, 15, "sout> temp=25\r\n") == 0, "SerialPrinter writes to the board console");
    check(board_test_delayed() == 5, "the board pauses 5 ms after a printed line");

    board_test_receive("\x1b", 1, 0);
    console.runPrompt();
    check(!cancelled, "a lone Esc waits for the timeout");
    board_test_advance(100);
    console.runPrompt();
    check(cancelled, "then cancels the line");

    board_test_receive("\x1b[D", 3, 1); // Left, at 9600 baud: a byte each millisecond
    press_any_key();
    check(sent().find("Press any key...\r\n") != std::string::npos, "press_any_key() uses the board console");
    board_test_receive("ok\r", 3, 0);
    for (int i = 0; i < 8; i++)
        console.runPrompt();
    check(line == "ok", "press_any_key() leaves nothing of the key to the next prompt");

    // The LCD printer on the board: pages turn on board_millis(), and ConsoleLcd draws
    // on the board console.
    typedef ConsoleLcd<16, 2> Lcd1602;
    Lcd1602 display{ };
    LcdScreen<Lcd1602> screen{ display, 2, 1000 };
    for (int frame = 0; frame < 2; frame++) {
        {
            LcdPrinter<Lcd1602> lcd{ screen };
            lcd.println("B1=3.80");
            lcd.println(" 75.00%");
            lcd.println("B2=3.79");
            lcd.println(" 74.00%");
            lcd.print("I=");
            lcd.println(1.23);
        }
        if (frame == 0)
            board_test_advance(1000);
    }
    display.draw();
    check(sent().find("+----------------+\r\n|I=1.23          |\r\n|                |\r\n") != std::string::npos,
          "the LCD printer turns pages on the board's clock and draws on its console");

    std::printf("board_test: %s\n", failures == 0 ? "all checks passed" : "FAILED");
    return failures == 0 ? 0 : 1;
}
