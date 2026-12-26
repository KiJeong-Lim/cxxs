// Host tests for the console IO layer (src/io.cpp) on the scripted console in fake_os.c:
// key decoding for VT100 and conio input, the line editor against a model, what the
// editor leaves on the screen, and SerialPrinter's output. Run with `make test`.

#include "io.hpp"

#include <climits>
#include <cstdio>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
void fake_reset(void);
void fake_input(const char *bytes, size_t count);
size_t fake_input_left(void);
const char *fake_output(size_t *size);
void fake_clear_output(void);
void fake_advance(unsigned long int ms);
int fake_blocked(void);
void fake_set_charset(int which);
unsigned long int fake_delayed_ms(void);
}

#define B(literal) std::string(literal, sizeof(literal) - 1) // keeps embedded '\0' bytes

namespace
{
    enum { UTF8 = 0, CP949 = 1, SINGLE = 2 };
    typedef KeyReader::Kind Kind;

    int checks = 0, failures = 0;

    std::string shown(const std::string &bytes)
    {
        std::string out;
        for (const unsigned char c : bytes) {
            if (c >= 0x20 && c < 0x7F && c != '\\')
                out += static_cast<char>(c);
            else {
                char hex[8];
                std::snprintf(hex, sizeof hex, "\\x%02X", c);
                out += hex;
            }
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

    std::string output()
    {
        size_t size = 0;
        const char *const bytes = fake_output(&size);
        return std::string(bytes, size);
    }

    std::string describe(const KeyReader::Key &key)
    {
        switch (key.kind) {
        case Kind::None: return "None";
        case Kind::Text: return "Text(" + shown(std::string(key.text, static_cast<std::size_t>(key.size))) + ")";
        case Kind::Left: return "Left";
        case Kind::Right: return "Right";
        case Kind::Home: return "Home";
        case Kind::End: return "End";
        case Kind::Delete: return "Delete";
        case Kind::Backspace: return "Backspace";
        case Kind::Enter: return "Enter";
        case Kind::Cancel: return "Cancel";
        }
        return "?";
    }

    enum { BYTE_MS = 33 }; // between two bytes that come one at a time, as on a serial line of 300 baud

    // Feeds `bytes` all at once or one at a time, collects the keys, then lets the timeout
    // pass and collects any more.
    std::string readKeys(const std::string &bytes, const int style, const bool one_by_one)
    {
        KeyReader reader{ style };
        std::string seen;
        auto collect = [&]() {
            for (int i = 0; i < 64; i++) {
                const KeyReader::Key key = reader.poll();
                if (key.kind == Kind::None)
                    return;
                seen += (seen.empty() ? "" : " ") + describe(key);
            }
        };

        fake_reset();
        if (one_by_one)
            for (const char c : bytes) {
                fake_input(&c, 1);
                collect();
                fake_advance(BYTE_MS);
                collect();
            }
        else {
            fake_input(bytes.data(), bytes.size());
            collect();
        }
        fake_advance(100);
        collect();
        check(!fake_blocked(), "reading " + shown(bytes) + " never waits for input");
        return seen.empty() ? "None" : seen;
    }

    struct KeyCase {
        std::string bytes;
        int charset;
        std::string expected;
    };

    void testKeys(const int style, const char *const name, const std::vector<KeyCase> &cases)
    {
        for (const KeyCase &c : cases) {
            fake_set_charset(c.charset);
            checkEqual(readKeys(c.bytes, style, false), c.expected, std::string(name) + " keys from " + shown(c.bytes));
            checkEqual(readKeys(c.bytes, style, true), c.expected, std::string(name) + " keys from " + shown(c.bytes) + " one byte at a time");
        }
        fake_set_charset(UTF8);
    }

    std::string submitted;
    bool got_line = false, got_cancel = false;

    void capture(const char *const line)
    {
        if (line == nullptr)
            got_cancel = true;
        else {
            got_line = true;
            submitted = line;
        }
    }

    void feed(IO &io, const std::string &bytes, const bool one_by_one)
    {
        if (one_by_one)
            for (const char c : bytes) {
                fake_input(&c, 1);
                for (int i = 0; i < 4; i++)
                    io.runPrompt();
                fake_advance(BYTE_MS);
                io.runPrompt();
            }
        else {
            fake_input(bytes.data(), bytes.size());
            for (int i = 0; i < 4096 && fake_input_left() > 0; i++)
                io.runPrompt();
            io.runPrompt();
        }
    }

    std::string submit(IO &io, const std::string &bytes, const bool one_by_one = false) // the line Enter gives
    {
        got_line = got_cancel = false;
        submitted.clear();
        feed(io, bytes, one_by_one);
        feed(io, "\r", false);
        return got_line ? submitted : got_cancel ? "<cancelled>" : "<nothing>";
    }

    int charSize(const unsigned char lead, const int charset)
    {
        if (charset == CP949)
            return lead >= 0x81 && lead <= 0xFE ? 2 : 1;
        if (charset == SINGLE)
            return 1;
        return utf8_char_size(lead);
    }

    // The last line a terminal would show, one cell per character, and the caret's cell.
    void screen(const std::string &out, const int charset, std::string &line, std::size_t &caret)
    {
        std::vector<std::string> cells;
        std::size_t col = 0;

        for (std::size_t i = 0; i < out.size(); ) {
            const unsigned char b = static_cast<unsigned char>(out[i]);
            if (b == '\r' || b == '\n') {
                if (b == '\n')
                    cells.clear();
                col = 0;
                i++;
                continue;
            }
            std::size_t size = static_cast<std::size_t>(charSize(b, charset));
            if (i + size > out.size())
                size = out.size() - i;
            if (cells.size() <= col)
                cells.resize(col + 1, " ");
            cells[col++] = out.substr(i, size);
            i += size;
        }
        line.clear();
        for (const std::string &cell : cells)
            line += cell;
        caret = col;
    }

    std::string trimRight(std::string s)
    {
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
        return s;
    }

    struct Model { // the intended editor: a list of characters and a caret
        std::vector<std::string> chars;
        std::size_t cursor = 0;
        std::size_t bytes() const
        {
            std::size_t n = 0;
            for (const std::string &c : chars)
                n += c.size();
            return n;
        }
        std::string text() const
        {
            std::string s;
            for (const std::string &c : chars)
                s += c;
            return s;
        }
    };

    struct Encoding { // how a console sends each kind of key
        int style;
        int charset;
        const char *name;
        std::vector<std::string> alphabet, left, right, home, end, del, backspace;
    };

    void fuzzEditor(const Encoding &e, const int sessions, const unsigned seed)
    {
        std::mt19937 rng(seed);
        int wrong_lines = 0, wrong_screens = 0;
        std::string first;
        auto pick = [&](const std::vector<std::string> &v) { return v[rng() % v.size()]; };

        fake_set_charset(e.charset);
        for (int s = 0; s < sessions; s++) {
            IO io{ e.style };
            Model m;
            std::string bytes;
            const bool one_by_one = rng() % 3 == 0;

            io.setPrompt(capture);
            fake_reset();
            for (int n = 1 + static_cast<int>(rng() % 80); n > 0; n--) {
                switch (rng() % 12) {
                case 0: bytes += pick(e.left); if (m.cursor > 0) m.cursor--; break;
                case 1: bytes += pick(e.right); if (m.cursor < m.chars.size()) m.cursor++; break;
                case 2: bytes += pick(e.home); m.cursor = 0; break;
                case 3: bytes += pick(e.end); m.cursor = m.chars.size(); break;
                case 4: bytes += pick(e.del); if (m.cursor < m.chars.size()) m.chars.erase(m.chars.begin() + static_cast<long>(m.cursor)); break;
                case 5:
                    bytes += pick(e.backspace);
                    if (m.cursor > 0) {
                        m.chars.erase(m.chars.begin() + static_cast<long>(m.cursor) - 1);
                        m.cursor--;
                    }
                    break;
                default: {
                    const std::string c = pick(e.alphabet);
                    bytes += c;
                    if (m.bytes() + c.size() <= 63) {
                        m.chars.insert(m.chars.begin() + static_cast<long>(m.cursor), c);
                        m.cursor++;
                    }
                }
                }
            }
            feed(io, bytes, one_by_one);
            std::string line;
            std::size_t caret = 0;
            screen(output(), e.charset, line, caret);
            const bool screen_ok = trimRight(line) == trimRight(m.text()) && caret == m.cursor;
            got_line = false;
            feed(io, "\r", false);
            const bool line_ok = got_line && submitted == m.text();
            if (!line_ok || !screen_ok) {
                if (first.empty())
                    first = "keys \"" + shown(bytes) + "\": expected \"" + shown(m.text()) + "\" caret " + std::to_string(m.cursor) +
                            ", got \"" + shown(submitted) + "\", screen \"" + shown(line) + "\" caret " + std::to_string(caret);
                wrong_lines += !line_ok;
                wrong_screens += !screen_ok;
            }
        }
        check(wrong_lines == 0 && wrong_screens == 0, std::string(e.name) + ": " + std::to_string(wrong_lines) + " wrong lines, " +
              std::to_string(wrong_screens) + " wrong screens in " + std::to_string(sessions) + " sessions; first: " + first);
        std::printf("  %s: %d random editing sessions match the model\n", e.name, sessions - (wrong_lines > wrong_screens ? wrong_lines : wrong_screens));
        fake_set_charset(UTF8);
    }

    void testKeyDecoding()
    {
        testKeys(OS_KEYS_VT100, "VT100", {
            { "\x1b[D", UTF8, "Left" }, { "\x1b[C", UTF8, "Right" }, { "\x1bOD", UTF8, "Left" }, { "\x1bOC", UTF8, "Right" },
            { "\x1b[H", UTF8, "Home" }, { "\x1b[1~", UTF8, "Home" }, { "\x1b[7~", UTF8, "Home" }, { "\x1bOH", UTF8, "Home" },
            { "\x1b[F", UTF8, "End" }, { "\x1b[4~", UTF8, "End" }, { "\x1b[8~", UTF8, "End" }, { "\x1bOF", UTF8, "End" },
            { "\x1b[3~", UTF8, "Delete" }, { "\x1b[1;5D", UTF8, "Left" }, { "\x1b[A", UTF8, "None" }, { "\x1b[5~", UTF8, "None" },
            { "\x1b[0000000003~", UTF8, "Delete" }, { "\x1b[4294967299~", UTF8, "None" }, // 2^32 + 3 is not 3
            { "\x1b[3;1;2;3;4;5;6;7;8;9;10;11~" "a", UTF8, "Delete Text(a)" }, { "\x1b[?64;1;2;6;9;15;16;17;18;21;22;28c" "a", UTF8, "Text(a)" },
            { "\x1b[[A" "a", UTF8, "Text(a)" }, { "\x1b[[E\x1b[D", UTF8, "Left" }, { "\x1b[[", UTF8, "None" }, // F1 and F5 on the Linux console
            { "\x7f", UTF8, "Backspace" }, { "\x08", UTF8, "Backspace" },
            { "\r", UTF8, "Enter" }, { "\n", UTF8, "Enter" }, { "\r\n", UTF8, "Enter" }, { "\r\r", UTF8, "Enter Enter" },
            { "\x03", UTF8, "Cancel" }, { "\x04", UTF8, "Cancel" }, { "\x1b", UTF8, "Cancel" }, { "\x1b" "a", UTF8, "Cancel Text(a)" },
            { "\x01\x02\x07\t", UTF8, "None" }, { "ab", UTF8, "Text(a) Text(b)" },
            { "\xc3\xa9", UTF8, "Text(\\xC3\\xA9)" }, { "\xea\xb0\x80", UTF8, "Text(\\xEA\\xB0\\x80)" },
            { "\xf0\x9f\x98\x80", UTF8, "Text(\\xF0\\x9F\\x98\\x80)" },
            { "\xff", UTF8, "None" }, { "\x80", UTF8, "None" }, { "\xea\xb0", UTF8, "None" }, { "\xea" "a", UTF8, "Text(a)" },
        });
        testKeys(OS_KEYS_CONIO, "conio", {
            { "\xe0K", SINGLE, "Left" }, { "\xe0M", SINGLE, "Right" }, { "\xe0G", SINGLE, "Home" }, { "\xe0O", SINGLE, "End" },
            { "\xe0S", SINGLE, "Delete" }, { B("\x00K"), SINGLE, "Left" }, { B("\x00S"), SINGLE, "Delete" }, { "\xe0H", SINGLE, "None" },
            { "\x08", SINGLE, "Backspace" }, { "\x7f", SINGLE, "Backspace" }, { "\r", SINGLE, "Enter" }, { "\r\n", SINGLE, "Enter" },
            { "\x1b", SINGLE, "Cancel" }, { "\x03", SINGLE, "Cancel" }, { "\x01", SINGLE, "None" }, { "a", SINGLE, "Text(a)" },
            { "\x82", SINGLE, "Text(\\x82)" }, { "\xe0", SINGLE, "Text(\\xE0)" },
            { "\xb0\xa1", CP949, "Text(\\xB0\\xA1)" }, { "\xe0\xa1", CP949, "Text(\\xE0\\xA1)" }, { "\xe0K", CP949, "Left" },
            { "\xb0", CP949, "None" }, { "\xe0", CP949, "None" }, { "\xb0" "A", CP949, "Text(\\xB0A)" },
            { "\xb0\r", CP949, "Enter" }, { "\xb0\x08", CP949, "Backspace" }, { B("\xb0\x00K"), CP949, "Left" }, // the second byte is missing
            { "\xc3\xa9", UTF8, "Text(\\xC3\\xA9)" }, { "\xea\xb0\x80", UTF8, "Text(\\xEA\\xB0\\x80)" }, // code page 65001
            { "\xf0\x9f\x98\x80", UTF8, "Text(\\xF0\\x9F\\x98\\x80)" }, { "\xe0\xb8\x81", UTF8, "Text(\\xE0\\xB8\\x81)" },
            { "\xe0K", UTF8, "Left" }, { B("\x00K"), UTF8, "Left" }, { "\xe0", UTF8, "None" }, { "\xea\xb0", UTF8, "None" }, { "\xea" "a", UTF8, "Text(a)" },
        });

        KeyReader reader{ OS_KEYS_CONIO }; // conio reports Esc as one byte: no timeout needed
        fake_reset();
        fake_input("\x1b", 1);
        checkEqual(describe(reader.poll()), "Cancel", "conio Esc arrives at once");

        KeyReader late{ OS_KEYS_CONIO }; // the second byte of a character never comes
        fake_reset();
        fake_set_charset(CP949);
        fake_input("\xb0", 1);
        late.poll();
        fake_advance(100);
        late.poll();
        fake_input("A", 1);
        checkEqual(describe(late.poll()), "Text(A)", "after the timeout, a first byte does not take the next key for its second one");
        fake_set_charset(UTF8);
    }

    void testEditor()
    {
        IO vt{ OS_KEYS_VT100 };
        vt.setPrompt(capture);
        fake_set_charset(UTF8);
        checkEqual(submit(vt, "abcd\x1b[D\x1b[D\x1b[D\x1b[3~"), "acd", "VT100: Delete removes the character at the caret");
        checkEqual(submit(vt, "abcd\x1b[D\x1b[D\x1b[D\x1b[3~", true), "acd", "VT100: the same, one byte at a time");
        checkEqual(submit(vt, "a\t\x01\x07" "b"), "ab", "VT100: control characters are not typed");
        checkEqual(submit(vt, "\xea\xb0\x80\xeb\x82\x98\x7f"), "\xea\xb0\x80", "VT100: Backspace removes a whole character");
        checkEqual(submit(vt, "\xea\xb0\x80\xeb\x82\x98\x1b[D\x1b[D\x1b[3~"), "\xeb\x82\x98", "VT100: Left and Delete step over whole characters");
        checkEqual(submit(vt, std::string(70, 'x')), std::string(63, 'x'), "VT100: a line holds 63 bytes");
        std::string full = "a";
        for (int i = 0; i < 20; i++)
            full += "\xea\xb0\x80";
        checkEqual(submit(vt, full + "\xc3\xa9" "b"), full + "\xc3\xa9", "VT100: 61 + 2 bytes fit, one more does not");
        checkEqual(submit(vt, full + "\xea\xb0\x80"), full, "VT100: a character that does not fit is left out whole");
        const std::string sixty = full.substr(1);
        checkEqual(submit(vt, sixty + "\xea\xb0\x80\xea\xb0\x80"), sixty + "\xea\xb0\x80", "VT100: 60 + 3 bytes fit exactly");

        fake_reset();
        got_cancel = false;
        feed(vt, "ab\x1b", false);
        check(!got_cancel, "VT100: a lone Esc waits for the timeout");
        fake_advance(100);
        vt.runPrompt();
        check(got_cancel, "VT100: a lone Esc cancels after the timeout");
        checkEqual(submit(vt, "ab\x03" "cd"), "cd", "VT100: Ctrl+C cancels the line");

        fake_reset();
        submit(vt, "hi");
        const std::string out = output();
        check(out.find("\r\n") != std::string::npos, "VT100: Enter moves to a new line with os.newline");

        IO dos{ OS_KEYS_CONIO };
        dos.setPrompt(capture);
        fake_set_charset(SINGLE);
        checkEqual(submit(dos, "abcd\xe0K\xe0K\xe0K\xe0S"), "acd", "conio: Delete removes the character at the caret");
        checkEqual(submit(dos, "abc" + B("\x00K") + B("\x00S")), "ab", "conio: keypad keys (0x00 prefix) work too");
        fake_set_charset(CP949);
        checkEqual(submit(dos, "\xb0\xa1\xc7\xd1\x08"), "\xb0\xa1", "conio, code page 949: Backspace removes a whole character");
        fake_set_charset(UTF8);
        checkEqual(submit(dos, "\xea\xb0\x80\xeb\x82\x98\x08"), "\xea\xb0\x80", "conio, code page 65001: Backspace removes a whole character");
        got_cancel = false;
        fake_reset();
        feed(dos, "ab\x1b", false);
        check(got_cancel, "conio: Esc cancels at once");
        fake_set_charset(UTF8);

        IO bare{ OS_KEYS_VT100 }; // no setPrompt(): must not call through a null pointer
        fake_reset();
        fake_input("x\r", 2);
        bool done = false;
        for (int i = 0; i < 4 && !done; i++)
            done = bare.runPrompt();
        check(done, "runPrompt() works before setPrompt()");

        fuzzEditor({ OS_KEYS_VT100, UTF8, "VT100, UTF-8",
                     { "a", "b", "Z", "0", " ", "\xc3\xa9", "\xea\xb0\x80", "\xf0\x9f\x98\x80" },
                     { "\x1b[D", "\x1bOD" }, { "\x1b[C", "\x1bOC" }, { "\x1b[H", "\x1b[1~", "\x1bOH" }, { "\x1b[F", "\x1b[4~", "\x1bOF" },
                     { "\x1b[3~" }, { "\x7f", "\x08" } }, 4000, 1);
        fuzzEditor({ OS_KEYS_CONIO, CP949, "conio, code page 949",
                     { "a", "b", "Z", "0", " ", "\xb0\xa1", "\xc7\xd1", "\xe0\xa1" },
                     { "\xe0K", B("\x00K") }, { "\xe0M", B("\x00M") }, { "\xe0G" }, { "\xe0O" }, { "\xe0S", B("\x00S") }, { "\x08" } }, 4000, 2);
        fuzzEditor({ OS_KEYS_CONIO, UTF8, "conio, code page 65001",
                     { "a", "b", "Z", "0", " ", "\xc3\xa9", "\xea\xb0\x80", "\xe0\xb8\x81", "\xf0\x9f\x98\x80" },
                     { "\xe0K", B("\x00K") }, { "\xe0M", B("\x00M") }, { "\xe0G" }, { "\xe0O" }, { "\xe0S", B("\x00S") }, { "\x08" } }, 4000, 4);
        fuzzEditor({ OS_KEYS_CONIO, SINGLE, "conio, single-byte code page",
                     { "a", "b", "Z", "0", " ", "\x82", "\xa4" },
                     { "\xe0K" }, { "\xe0M" }, { "\xe0G" }, { "\xe0O" }, { "\xe0S" }, { "\x08" } }, 4000, 3);
    }

    // Prompts that do more than read their line. The editor must be ready for the next line
    // before it calls them.
    IO *editor = nullptr;
    std::vector<std::string> prompted; // the lines that the prompts were given

    void throwingPrompt(const char *const line)
    {
        prompted.push_back(line);
        throw std::runtime_error{ "from the prompt" };
    }

    void nextPrompt(const char *const line)
    {
        prompted.push_back(std::string{ "next: " } + line);
    }

    void switchingPrompt(const char *const line)
    {
        editor->setPrompt(nextPrompt);
        prompted.push_back(line);
    }

    void askingPrompt(const char *const line) // asks for another line, as a menu would
    {
        editor->setPrompt(nextPrompt);
        while (!editor->runPrompt()) {
        }
        editor->setPrompt(askingPrompt);
        prompted.push_back(line);
    }

    std::string linesGiven(const IO::Prompt prompt, const std::string &bytes)
    {
        IO io{ OS_KEYS_VT100 };
        std::string res{ };

        editor = &io;
        prompted.clear();
        io.setPrompt(prompt);
        fake_reset();
        fake_input(bytes.data(), bytes.size());
        while (fake_input_left() > 0)
            try {
                io.runPrompt();
            }
            catch (const std::runtime_error &) {
            }
        for (const std::string &line : prompted)
            res += "[" + line + "]";
        return res;
    }

    void testPrompts()
    {
        checkEqual(linesGiven(throwingPrompt, "one\rtwo\r"), "[one][two]", "a prompt that throws leaves nothing of its line behind");
        checkEqual(linesGiven(switchingPrompt, "one\rtwo\r"), "[one][next: two]", "a prompt that sets another one can still read its line");
        checkEqual(linesGiven(askingPrompt, "one\rtwo\rthree\rfour\r"), "[next: two][one][next: four][three]", "a prompt that asks for a line itself");

        IO io{ OS_KEYS_VT100 }; // another prompt while a line is being typed: that line is dropped
        std::string line{ };
        std::size_t caret = 0;
        io.setPrompt(capture);
        fake_reset();
        feed(io, "hello", false);
        io.setPrompt(capture);
        feed(io, "x", false);
        screen(output(), UTF8, line, caret);
        checkEqual(line, "x", "the next line does not start over what was typed before setPrompt()");
        checkEqual(submit(io, ""), "x", "nor does it contain that");
        fake_reset();
        io.setPrompt(capture);
        checkEqual(output(), "", "setPrompt() writes nothing when nothing was typed");
    }

    void testSerialPrinter()
    {
        fake_reset();
        scratch::sout << "x=" << 5 << ' ' << 2.5;
        checkEqual(output(), "sout> x=5 2.5\r\n", "prefix, items and os.newline");
        check(fake_delayed_ms() == 5, "one pause of os.line_delay_ms per line, not per item");

        fake_reset();
        scratch::sout << 3u << ' ' << -4L << ' ' << 5UL << ' ' << -6LL << ' ' << 7ULL << ' ' << std::size_t{ 8 } << ' '
                      << short{ 9 } << ' ' << static_cast<unsigned short>(10) << ' ' << static_cast<signed char>(-11);
        checkEqual(output(), "sout> 3 -4 5 -6 7 8 9 10 -11\r\n", "every integer type");

        fake_reset();
        scratch::sout << LLONG_MIN << ' ' << ULLONG_MAX << ' ' << 0;
        checkEqual(output(), "sout> -9223372036854775808 18446744073709551615 0\r\n", "integer limits");

        fake_reset();
        const char *const nothing = nullptr;
        scratch::sout << static_cast<unsigned char>(65) << ' ' << 'A' << ' ' << true << ' ' << false << ' ' << nothing;
        checkEqual(output(), "sout> 0x41 A true false (null)\r\n", "byte in hex, char, bool, null string");

        fake_reset();
        std::stringstream ss;
        ss << "ss";
        scratch::sout << String("str") << ' ' << ss << ' ' << 3.141592 << ' ' << 1e20;
        checkEqual(output(), "sout> str ss 3.14159 1e+20\r\n", "String, stringstream, double");

        fake_reset();
        scratch::serr << "oops";
        scratch::sout << "fine";
        checkEqual(output(), "serr> oops\r\nsout> fine\r\n", "serr shares the line with sout, told apart by its prefix");
        check(fake_delayed_ms() == 10, "two lines, two pauses");
    }
}

int main()
{
    std::printf("io_test\n");
    testKeyDecoding();
    testEditor();
    testPrompts();
    testSerialPrinter();
    std::printf("io_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
