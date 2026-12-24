// Host test for the Windows backend in src/cscratch.c, built with fake_windows/windows.h and
// run on the model of a Windows console below: the bytes that each kind of key gives, the
// line editor with Hangul from an input method and with Ctrl+C, and the console's mode. Run
// with `make test`.

#include "io.hpp"

#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "fake_windows/windows.h"

#define B(literal) std::string(literal, sizeof(literal) - 1) // keeps embedded '\0' bytes

// The model, after what Microsoft documents: a queue of events, the mode and the code page
// of the input, and a clock that moves only in Sleep() and while ReadConsoleInputW() waits.
namespace
{
    struct Console {
        bool exists = true;
        UINT code_page = 949;
        DWORD mode = 0x01F7 | ENABLE_VIRTUAL_TERMINAL_INPUT; // the usual one, and what a program before this one left on
        DWORD clock = 1000;
        DWORD waited = 0;    // in ReadConsoleInputW()
        int interrupts = 0;  // Ctrl+C that would have ended the program
        std::deque<INPUT_RECORD> queue;
        std::deque<std::pair<DWORD, INPUT_RECORD>> coming; // what is still to happen, and when
        std::vector<void (*)(void)> at_exit;

        void look() // for what has happened by now
        {
            for (; !coming.empty() && coming.front().first <= clock; coming.pop_front()) {
                const INPUT_RECORD &event = coming.front().second;
                const KEY_EVENT_RECORD &key = event.Event.KeyEvent;
                const bool ctrl_c = event.EventType == KEY_EVENT && key.wVirtualKeyCode == 'C' && (key.dwControlKeyState & LEFT_CTRL_PRESSED);

                if (ctrl_c && (mode & ENABLE_PROCESSED_INPUT)) // the system takes it: it does not get into the queue
                    interrupts += key.bKeyDown;
                else
                    queue.push_back(event);
            }
        }
    } model;

    std::string encoded(const UINT code_page, const unsigned long c) // the few Korean characters that the test uses, and all of UTF-8
    {
        static const struct { unsigned long c; const char *bytes; } korean[] = {
            { 0xAC00, "\xB0\xA1" }, { 0xB098, "\xB3\xAA" }, { 0xB2E4, "\xB4\xD9" },
            { 0xB620, "\x8C\x63" }, { 0x80E5, "\xE0\xA1" }, { 0x2605, "\xA1\xDA" },
        };
        const int more = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3; // bytes after the first
        std::string bytes;

        if (c < 0x80)
            return std::string(1, static_cast<char>(c));
        if (code_page == CP_UTF8 && c >= 0xD800 && c <= 0xDFFF) // half a character: U+FFFD stands for it
            return "\xEF\xBF\xBD";
        if (code_page != CP_UTF8) {
            for (const auto &k : korean)
                if (k.c == c)
                    return k.bytes;
            return "?";
        }
        bytes += static_cast<char>((more == 1 ? 0xC0 : more == 2 ? 0xE0 : 0xF0) | (c >> (6 * more)));
        for (int i = more; i-- > 0; )
            bytes += static_cast<char>(0x80 | ((c >> (6 * i)) & 0x3F));
        return bytes;
    }
}

extern "C" {
HANDLE CreateFileA(const char *const name, const DWORD access, const DWORD share, void *, const DWORD disposition, DWORD, HANDLE)
{
    const bool right = std::strcmp(name, "CONIN$") == 0 && access == (GENERIC_READ | GENERIC_WRITE) && share == (FILE_SHARE_READ | FILE_SHARE_WRITE)
                    && disposition == OPEN_EXISTING;
    return model.exists && right ? &model : INVALID_HANDLE_VALUE;
}

BOOL GetConsoleMode(const HANDLE console, DWORD *const mode)
{
    if (console != &model || !model.exists)
        return 0;
    *mode = model.mode;
    return 1;
}

BOOL SetConsoleMode(const HANDLE console, const DWORD mode)
{
    if (console != &model || !model.exists)
        return 0;
    model.mode = mode;
    return 1;
}

BOOL GetNumberOfConsoleInputEvents(const HANDLE console, DWORD *const count)
{
    if (console != &model || !model.exists)
        return 0;
    model.look();
    *count = static_cast<DWORD>(model.queue.size());
    return 1;
}

BOOL ReadConsoleInputW(const HANDLE console, INPUT_RECORD *const events, const DWORD size, DWORD *const count)
{
    if (console != &model || !model.exists)
        return 0;
    for (model.look(); model.queue.empty(); model.look()) {
        if (model.coming.empty()) // a real one would wait for ever
            return 0;
        model.clock++;
        model.waited++;
    }
    for (*count = 0; *count < size && !model.queue.empty(); ++*count) {
        events[*count] = model.queue.front();
        model.queue.pop_front();
    }
    return 1;
}

UINT GetConsoleCP(void)
{
    return model.code_page;
}

BOOL IsDBCSLeadByteEx(const UINT code_page, const BYTE byte)
{
    return code_page == 949 && byte >= 0x81 && byte <= 0xFE;
}

int WideCharToMultiByte(const UINT code_page, const DWORD flags, const WCHAR *const text, const int units, char *const bytes, const int size,
                        const char *const instead, BOOL *const used)
{
    std::string out;

    if (flags != 0 || instead != nullptr || used != nullptr) // not allowed with UTF-8
        return 0;
    for (int i = 0; i < units; i++) {
        unsigned long c = text[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < units && text[i + 1] >= 0xDC00 && text[i + 1] <= 0xDFFF)
            c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00u);
        out += encoded(code_page, c);
    }
    if (out.size() > static_cast<std::size_t>(size))
        return 0;
    std::memcpy(bytes, out.data(), out.size());
    return static_cast<int>(out.size());
}

void Sleep(const DWORD ms)
{
    model.clock += ms;
}

DWORD GetTickCount(void)
{
    return model.clock - model.clock % 16; // as coarse as on Windows
}

int atexit(void (*const function)(void))
{
    model.at_exit.push_back(function);
    return 0;
}

size_t fwrite(const void *, size_t, const size_t count, FILE *) // what the editor shows is io_test's business
{
    return count;
}

int system(const char *)
{
    return 0;
}
}

namespace
{
    int checks = 0, failures = 0;

    std::string shown(const std::string &bytes)
    {
        std::string out;
        for (const unsigned char c : bytes) {
            char hex[8];
            std::snprintf(hex, sizeof hex, "\\x%02X", c);
            out += c >= 0x20 && c < 0x7F && c != '\\' ? std::string(1, static_cast<char>(c)) : hex;
        }
        return out;
    }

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
        check(got == expected, what + ": expected \"" + shown(expected) + "\", got \"" + shown(got) + "\"");
    }

    void happens(const DWORD after, const INPUT_RECORD &event) // so many ms after the last one
    {
        model.coming.push_back({ (model.coming.empty() ? model.clock : model.coming.back().first) + after, event });
    }

    void happens(const DWORD after, const int type) // something that is not a key
    {
        INPUT_RECORD event{ };

        event.EventType = static_cast<WORD>(type);
        happens(after, event);
    }

    enum Move { UP = 0, DOWN = 1 };

    void key(const DWORD after, const Move move, const int code, const char16_t unit = 0, const DWORD state = 0, const int repeat = 1)
    {
        INPUT_RECORD event{ };

        event.EventType = KEY_EVENT;
        event.Event.KeyEvent.bKeyDown = move;
        event.Event.KeyEvent.wRepeatCount = static_cast<WORD>(repeat);
        event.Event.KeyEvent.wVirtualKeyCode = static_cast<WORD>(code);
        event.Event.KeyEvent.uChar.UnicodeChar = unit;
        event.Event.KeyEvent.dwControlKeyState = state;
        happens(after, event);
    }

    void press(const int code, const char16_t unit = 0, const DWORD state = 0) // and let go
    {
        key(20, DOWN, code, unit, state);
        key(20, UP, code, unit, state);
    }

    // Text from an input method: one event for each character when it is finished, without a key
    // code, and none for letting it go. What comes next is the key that was typed, `held` ms later.
    void typeWithIme(const std::u16string &text, const DWORD held)
    {
        for (const char16_t unit : text) {
            key(100, DOWN, 0, unit);
            key(held, UP, 'K');
        }
    }

    std::string bytesRead() // by a loop that polls, until nothing more happens
    {
        const DWORD waited = model.waited;
        std::string bytes;

        for (bool over = false; !over; os.delay(5)) {
            over = model.coming.empty();
            while (os.kbhit())
                bytes += static_cast<char>(os.getch());
        }
        check(model.waited == waited, "getch() never waits when kbhit() has said that there is a byte: " + shown(bytes));
        return bytes;
    }

    const std::u16string GA_NA_DA = u"\uAC00\uB098\uB2E4";
    const std::string KOREAN = "\xB0\xA1\xB3\xAA\xB4\xD9", UTF8 = "\xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4"; // the same in the two code pages

    void testBytes()
    {
        const struct {
            const char *what;
            void (*type)(void);
            std::string korean, utf8; // the bytes in code page 949, and in 65001
        } cases[] = {
            { "letters, with Shift",
              [] { press('A', u'a'); key(20, DOWN, VK_SHIFT, 0, SHIFT_PRESSED); press('B', u'B', SHIFT_PRESSED); key(20, UP, VK_SHIFT); },
              "aB", "aB" },
            { "Enter, Backspace, Esc and Ctrl+C",
              [] { press(VK_RETURN, u'\r'); press(VK_BACK, u'\b'); press(VK_ESCAPE, 0x1B); press('C', 0x03, LEFT_CTRL_PRESSED); },
              "\r\b\x1B\x03", "\r\b\x1B\x03" },
            { "Hangul from an input method", [] { typeWithIme(GA_NA_DA, 60); }, KOREAN, UTF8 },
            { "Hangul from an input method, all at once", [] { for (const char16_t c : GA_NA_DA) key(0, DOWN, 0, c); }, KOREAN, UTF8 },
            { "Hangul from the clipboard", [] { for (const char16_t c : GA_NA_DA) press(0, c); }, KOREAN, UTF8 },
            { "a syllable whose second byte is a letter", [] { typeWithIme(u"\uB620", 60); }, "\x8C\x63", "\xEB\x98\xA0" },
            { "a character that starts with 0xE0, as conio's keys can", [] { typeWithIme(u"\u80E5", 60); }, "\xE0\xA1", "\xE8\x83\xA5" },
            { "keys held down, each as one event",
              [] { key(20, DOWN, 'A', u'a', 0, 3); key(20, UP, 'A', u'a'); key(20, DOWN, VK_LEFT, 0, ENHANCED_KEY, 2); press('B', u'b'); },
              B("aaa\x00K\x00Kb"), B("aaa\x00K\x00Kb") },
            { "a character typed as a number on the keypad, with Alt held",
              [] { key(20, DOWN, VK_MENU, 0, LEFT_ALT_PRESSED); press(VK_NUMPAD0 + 9, 0, LEFT_ALT_PRESSED);
                   press(VK_LEFT, 0, LEFT_ALT_PRESSED); /* 4 without Num Lock */ key(20, UP, VK_MENU, 0x2605); },
              "\xA1\xDA", "\xE2\x98\x85" },
            { "an arrow with Alt held",
              [] { key(20, DOWN, VK_MENU, 0, LEFT_ALT_PRESSED); press(VK_LEFT, 0, LEFT_ALT_PRESSED | ENHANCED_KEY); key(20, UP, VK_MENU); },
              B("\x00K"), B("\x00K") },
            { "keys that type nothing by themselves",
              [] { for (const int code : { VK_SHIFT, VK_CONTROL, VK_MENU, VK_CAPITAL, VK_HANGUL }) press(code); }, "", "" },
            { "the mouse, the focus and the size of the window",
              [] { for (const int type : { MOUSE_EVENT, FOCUS_EVENT, WINDOW_BUFFER_SIZE_EVENT }) happens(20, type); }, "", "" },
        };
        const struct { int code, conio; } special[] = {
            { VK_F1, 59 }, { VK_F1 + 1, 60 }, { VK_F10, 68 }, { VK_F11, 133 }, { VK_F12, 134 }, { VK_HOME, 71 }, { VK_UP, 72 }, { VK_PRIOR, 73 },
            { VK_LEFT, 75 }, { VK_CLEAR, 76 }, { VK_RIGHT, 77 }, { VK_END, 79 }, { VK_DOWN, 80 }, { VK_NEXT, 81 }, { VK_INSERT, 82 }, { VK_DELETE, 83 },
        };

        for (const UINT code_page : { 949, CP_UTF8 }) {
            model.code_page = code_page;
            for (const auto &c : cases) {
                c.type();
                checkEqual(bytesRead(), code_page == CP_UTF8 ? c.utf8 : c.korean, std::string(c.what) + ", code page " + std::to_string(code_page));
            }
        }
        for (const auto &s : special)
            for (const DWORD state : { 0, ENHANCED_KEY }) { // on the keypad, and beside it
                press(s.code, 0, state);
                checkEqual(bytesRead(), std::string(1, '\0') + static_cast<char>(s.conio), "virtual key " + std::to_string(s.code));
            }
    }

    void testCharSize()
    {
        const struct { UINT code_page; int byte, size; } cases[] = {
            { 949, 'a', 1 }, { 949, 0x80, 1 }, { 949, 0xB0, 2 }, { 437, 0x82, 1 }, { 437, 0xE0, 1 },
            { CP_UTF8, 'a', 1 }, { CP_UTF8, 0xC3, 2 }, { CP_UTF8, 0xEA, 3 }, { CP_UTF8, 0xF0, 4 },
        };

        for (const auto &c : cases) {
            model.code_page = c.code_page;
            check(os.char_size(c.byte) == c.size, "the size of a character that starts with byte " + std::to_string(c.byte) + ", code page " + std::to_string(c.code_page));
        }
    }

    void testUtf8() // nearly every character, through the key reader
    {
        KeyReader reader{ };
        unsigned long wrong = 0;

        model.code_page = CP_UTF8;
        for (unsigned long c = 0x20; c <= 0x10FFFF; c += c < 0x10000 ? 1 : 0x101) {
            if (c == 0x7F || (c >= 0xD800 && c <= 0xDFFF)) // Ctrl+Backspace, and halves of characters
                continue;
            if (c >= 0x10000)
                key(0, DOWN, 0, static_cast<char16_t>(0xD800 + ((c - 0x10000) >> 10)));
            key(0, DOWN, 0, static_cast<char16_t>(c < 0x10000 ? c : 0xDC00 + (c & 0x3FF)));

            const KeyReader::Key got = reader.poll();
            if (got.kind != KeyReader::Kind::Text || std::string(got.text, static_cast<std::size_t>(got.size)) != encoded(CP_UTF8, c))
                wrong++;
        }
        check(wrong == 0, std::to_string(wrong) + " characters of UTF-8 are not read as one key each");
        for (const char16_t unit : { 0xD83D, 0x61, 0xDE00, 0x62 })
            key(0, DOWN, 0, unit);
        checkEqual(bytesRead(), "a\xEF\xBF\xBD" "b", "two halves of a character with a letter between them");
    }

    std::string lines; // that the prompt was given

    void prompt(const char *const line)
    {
        lines += line == nullptr ? "(cancelled)" : "[" + std::string(line) + "]";
    }

    std::string edited() // the lines from what is coming
    {
        IO io{ };

        lines.clear();
        io.setPrompt(prompt);
        for (int quiet = 0; quiet < 50; quiet = model.coming.empty() ? quiet + 1 : 0) { // until 250 ms after the last event
            io.runPrompt();
            os.delay(5);
        }
        return lines;
    }

    void testEditor()
    {
        for (const UINT code_page : { 949, CP_UTF8 }) {
            const std::string text = code_page == CP_UTF8 ? UTF8 : KOREAN, where = ", code page " + std::to_string(code_page);

            model.code_page = code_page;
            for (const int held : { 0, 30, 60, 90, 120, 1000 }) {
                typeWithIme(GA_NA_DA, static_cast<DWORD>(held));
                press(VK_RETURN, u'\r');
                checkEqual(edited(), "[" + text + "]", "Hangul from an input method, each key held for " + std::to_string(held) + " ms" + where);
            }
            typeWithIme(GA_NA_DA, 60);
            press(VK_BACK, u'\b');
            press(VK_LEFT, 0, ENHANCED_KEY);
            press(VK_DELETE, 0, ENHANCED_KEY);
            press(VK_RETURN, u'\r');
            checkEqual(edited(), "[" + text.substr(0, text.size() / 3) + "]", "Backspace, Left and Delete each take a whole syllable" + where);
        }

        const int interrupts = model.interrupts;

        press('A', u'a');
        press('C', 0x03, LEFT_CTRL_PRESSED);
        press('B', u'b');
        press(VK_RETURN, u'\r');
        press('C', u'c');
        press(VK_ESCAPE, 0x1B);
        checkEqual(edited(), "(cancelled)[b](cancelled)", "Ctrl+C cancels the line, as Esc does");
        check(model.interrupts == interrupts, "Ctrl+C does not end the program while keys are read");
    }

    void testAnyKey()
    {
        const DWORD start = model.clock;

        key(500, DOWN, VK_SHIFT, 0, SHIFT_PRESSED);
        happens(500, MOUSE_EVENT);
        press(VK_LEFT, 0, ENHANCED_KEY);
        press_any_key();
        check(model.clock - start > 1000, "press_any_key() waits for more than Shift or the mouse");
        checkEqual(bytesRead(), "", "and takes the whole key");
    }

    void testMode()
    {
        const DWORD usual = model.mode, wanted = usual & ~static_cast<DWORD>(ENABLE_PROCESSED_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT);

        press('C', 0x03, LEFT_CTRL_PRESSED);
        os.delay(100);
        model.look();
        check(model.interrupts == 1 && model.mode == usual, "Ctrl+C ends the program until the first key is read, as during a long search");
        press('A', u'a');
        check(os.getch() == 'a' && model.mode == wanted, "from then on it is a key, and the arrows are keys");
        model.mode = usual;
        os.kbhit();
        check(model.mode == wanted, "even if another program changes the mode");
        for (void (*const function)(void) : model.at_exit)
            function();
        check(model.at_exit.size() == 1 && model.mode == usual, "when the program exits, the mode is as it was");
    }

    void testGone() // the console goes away while the editor waits
    {
        model.exists = false;
        checkEqual(edited(), "(cancelled)", "when the console goes away, the editor is cancelled, once");
    }

    void testNone() // there is no console from the start
    {
        model.exists = false;
        checkEqual(bytesRead(), "\x03", "without a console there is one Ctrl+C to read");
        check(os.getch() == 0x03 && !os.kbhit(), "and nothing waits for a key");
    }
}

int main(const int argc, char **)
{
    std::printf("console_test\n");
    if (argc == 1) {
        testMode();
        testBytes();
        testCharSize();
        testUtf8();
        testEditor();
        testAnyKey();
        testGone();
    }
    else // `console_test without a console`: a second run, as the backend looks for the console only once
        testNone();
    std::printf("console_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
