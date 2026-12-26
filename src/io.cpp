#include "io.hpp"
#include "pprinters.hpp"

#include <cstdio>
#include <cstring>

#ifndef SCRATCH_BOARD
#include <sstream>
#endif

SerialPrinter scratch::sout{ "sout> " };
SerialPrinter scratch::serr{ "serr> " };

namespace
{
    void writeText(const char *const s)
    {
        os.write(s, std::strlen(s));
    }

    void writeUnsigned(unsigned long long int value)
    {
        char digits[20]; // 18446744073709551615 has 20 digits
        int n = 0;

        do {
            digits[sizeof digits - 1 - n++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);
        os.write(digits + sizeof digits - n, static_cast<std::size_t>(n));
    }

    void writeSigned(const long long int value)
    {
        if (value < 0) {
            os.write("-", 1);
            writeUnsigned(0ULL - static_cast<unsigned long long int>(value));
        }
        else
            writeUnsigned(static_cast<unsigned long long int>(value));
    }

    char hex2char(const unsigned int hex)
    {
        return hex >= 16 ? '\0' : "0123456789ABCDEF"[hex];
    }

    int leadingNumber(const unsigned char *const s, const int size) // its first four digits: no key has more
    {
        int n = 0;
        for (int i = 0; i < size && n < 1000 && s[i] >= '0' && s[i] <= '9'; i++)
            n = 10 * n + (s[i] - '0');
        return n;
    }

    KeyReader::Kind csiKey(const unsigned char final, const int param) // ESC [ param final
    {
        switch (final) {
        case 'D':
            return KeyReader::Kind::Left;
        case 'C':
            return KeyReader::Kind::Right;
        case 'H':
            return KeyReader::Kind::Home;
        case 'F':
            return KeyReader::Kind::End;
        case '~':
            if (param == 1 || param == 7)
                return KeyReader::Kind::Home;
            if (param == 4 || param == 8)
                return KeyReader::Kind::End;
            if (param == 3)
                return KeyReader::Kind::Delete;
            return KeyReader::Kind::None;
        default: // Up, Down, function keys, ...
            return KeyReader::Kind::None;
        }
    }

    KeyReader::Kind conioKey(const unsigned char code) // 0x00 or 0xE0, then code
    {
        switch (code) {
        case 71:
            return KeyReader::Kind::Home;
        case 75:
            return KeyReader::Kind::Left;
        case 77:
            return KeyReader::Kind::Right;
        case 79:
            return KeyReader::Kind::End;
        case 83:
            return KeyReader::Kind::Delete;
        default: // Up, Down, F1, ...
            return KeyReader::Kind::None;
        }
    }

    bool leaving = false;

    void echo(const char *const line)
    {
        if (line == nullptr) {
            leaving = true;
            scratch::sout << "Leaving the prompt...";
        }
        else
            scratch::sout << "echo: " << line;
    }
}

void test::io()
{
    IO console{ };

    leaving = false;
    console.setPrompt(echo);
    scratch::sout << "Type a line and press Enter; Esc leaves.";
    while (!leaving) {
        console.runPrompt();
        os.delay(5);
    }
}

void test::serialprinter()
{
    scratch::sout << "hello" << ' ' << 1234 << ' ' << 3.141592;
    scratch::sout << "world" << ' ' << 5678 << ' ' << 2.718281;
}

namespace
{
    typedef ConsoleLcd<16, 2> SmallLcd;
    typedef ConsoleLcd<20, 4> LargeLcd;

    // MeCapstone's screen while charging: each cell's voltage and charge, then the current.
    // Written once for every display: an LcdPrinter of any display is an LcdPrinterBase.
    void printCharging(LcdPrinterBase &lcd, const double (&volts)[2], const double (&charge)[2], const double current)
    {
        for (int i = 0; i < 2; i++) {
            lcd.print("B");
            lcd.print(i + 1);
            lcd.print("=");
            lcd.println(volts[i]);
            lcd.print(" ");
            lcd.print(charge[i]);
            lcd.println("%");
        }
        lcd.print("I=");
        lcd.println(current, 3);
    }

    template <typename Display>
    void showCharging(LcdScreen<Display> &screen, const double (&volts)[2], const double (&charge)[2], const double current)
    {
        LcdPrinter<Display> lcd{ screen };

        printCharging(lcd, volts, charge, current);
    }

    template <typename Display>
    void drawLcd(const Display &lcd, unsigned long int &sent)
    {
        const unsigned long int now = lcd.sent() - sent;

        lcd.draw();
        scratch::sout << "(" << now << (now == 1 ? " character" : " characters") << " sent to the display)";
        sent = lcd.sent();
    }
}

// MeCapstone's screens on LCDs drawn on the console.
void test::lcd()
{
    SmallLcd small{ };
    LargeLcd large{ };
    LcdScreen<SmallLcd> screen{ small, 2, 1000 };
    LcdScreen<LargeLcd> wide{ large, 2, 1000 };
    double volts[2] = { 3.81, 3.79 };
    const double charge[2] = { 75.0, 100.0 };
    unsigned long int sent = 0, sent_large = 0;

    scratch::sout << "A 16x2 LCD in two sections a row, as in MeCapstone:";
    {
        LcdPrinter<SmallLcd> lcd{ screen };
        lcd.println("> SYSTEM");
        lcd.println(" ONLINE");
        lcd.println("VERSION");
        lcd.print("= ");
        lcd.println(2.0);
    }
    drawLcd(small, sent);
    scratch::sout << "A message too long for a section wraps at spaces:";
    {
        LcdPrinter<SmallLcd> lcd{ screen };
        lcd.println("ALL CELLS ARE RECOGNIZED");
    }
    drawLcd(small, sent);
    scratch::sout << "Five items need three rows, so they come in pages, a second each.";
    scratch::sout << "-12.3456, printed with 3 decimals, keeps 2 to fit in its section:";
    for (int frame = 0; frame < 3; frame++) {
        if (frame > 0)
            os.delay(1100); // more than a page's second, as a clock may tick only every 16 ms (Windows)
        showCharging(screen, volts, charge, -12.3456);
        drawLcd(small, sent);
    }
    scratch::sout << "B1 goes from 3.81 to 3.82 within the second: one cell changes.";
    volts[0] = 3.82;
    showCharging(screen, volts, charge, -12.3456);
    drawLcd(small, sent);
    scratch::sout << "The same screen on a 20x4 LCD: one page, every decimal.";
    showCharging(wide, volts, charge, -12.3456);
    drawLcd(large, sent_large);
}

KeyReader::KeyReader(const int style)
    : style{ style }, pending{ }, pending_size{ 0 }, pending_since{ 0 }, after_cr{ false }
{
}

KeyReader::Key KeyReader::poll()
{
    Key key{ Kind::None, 0, { } };

    for (int budget = BYTES_PER_POLL; budget > 0; budget--) {
        if (pending_size > 0) {
            const int used = decode(key);
            if (used > 0) {
                drop(used);
                if (key.kind != Kind::None)
                    return key;
                continue;
            }
        }
        if (!os.kbhit()) {
            if (pending_size > 0 && os.millis() - pending_since >= static_cast<unsigned long int>(TIMEOUT_MS)) {
                drop(giveUp(key));
                if (key.kind != Kind::None)
                    return key;
                continue;
            }
            break;
        }
        const int byte = os.getch();
        if (pending_size == PENDING_MAX) // only ESC [ can go on this long: its key is in what came first and last
            pending_size--;
        pending[pending_size++] = static_cast<unsigned char>(byte);
        pending_since = os.millis();
    }
    return Key{ Kind::None, 0, { } };
}

int KeyReader::decode(Key &key) // bytes used from `pending`, or 0 if more are needed
{
    const unsigned char b = pending[0];

    if (b == '\n' && after_cr) { // the '\n' of "\r\n"
        after_cr = false;
        return 1;
    }
    after_cr = b == '\r';
    return style == OS_KEYS_VT100 ? decodeVt100(key) : decodeConio(key);
}

int KeyReader::decodeVt100(Key &key) const
{
    const unsigned char b = pending[0];

    if (b == 0x1B) {
        if (pending_size < 2)
            return 0;
        if (pending[1] == '[') { // CSI: ESC [ parameters final
            if (pending_size > 2 && pending[2] == '[') // F1 to F5 on the Linux console: ESC [ [ A to E
                return pending_size > 3 ? 4 : 0;
            for (int i = 2; i < pending_size; i++) {
                const unsigned char c = pending[i];
                if (c >= 0x40 && c <= 0x7E) {
                    key.kind = csiKey(c, leadingNumber(pending + 2, i - 2));
                    return i + 1;
                }
                if (c < 0x20 || c > 0x3F) // not part of a CSI sequence
                    return i;
            }
            return 0;
        }
        if (pending[1] == 'O') { // SS3: ESC O final
            if (pending_size < 3)
                return 0;
            key.kind = csiKey(pending[2], 0); // D, C, H, F as in CSI
            return 3;
        }
        key.kind = Kind::Cancel; // Esc, then an ordinary key
        return 1;
    }
    if (b == '\r' || b == '\n') {
        key.kind = Kind::Enter;
        return 1;
    }
    if (b == 0x08 || b == 0x7F) {
        key.kind = Kind::Backspace;
        return 1;
    }
    if (b == 0x03 || b == 0x04) { // Ctrl+C, Ctrl+D
        key.kind = Kind::Cancel;
        return 1;
    }
    if (b < 0x20) // other control characters
        return 1;
    if (b < 0x80)
        return text(key, 1);
    return decodeUtf8(key);
}

int KeyReader::decodeUtf8(Key &key) const // a character of more than one byte
{
    const int size = os.char_size(pending[0]);

    if (size < 2 || size > 4) // cannot start a UTF-8 character (or a broken char_size)
        return 1;
    for (int i = 1; i < size && i < pending_size; i++)
        if ((pending[i] & 0xC0) != 0x80) // broken character: drop its first byte
            return 1;
    if (pending_size < size)
        return 0;
    return text(key, size);
}

int KeyReader::decodeConio(Key &key) const
{
    const unsigned char b = pending[0];

    if (b == 0x00 || b == 0xE0) {
        if (pending_size < 2)
            return 0;
        // 0xE0 can also start a character, of two bytes in a double-byte code page and of
        // three in UTF-8. Its second byte is then 0xA0 or more, above the key codes that
        // matter here.
        if (b == 0x00 || pending[1] < 0xA0 || os.char_size(0xE0) < 2) {
            key.kind = conioKey(pending[1]);
            return 2;
        }
    }
    if (b == '\r' || b == '\n') {
        key.kind = Kind::Enter;
        return 1;
    }
    if (b == 0x08 || b == 0x7F) {
        key.kind = Kind::Backspace;
        return 1;
    }
    if (b == 0x1B || b == 0x03) { // Esc, Ctrl+C
        key.kind = Kind::Cancel;
        return 1;
    }
    if (b < 0x20)
        return 1;
    if (b >= 0x80 && os.char_size(0xE0) == 3) // the code page is UTF-8
        return decodeUtf8(key);
    if (b < 0x80 || os.char_size(b) != 2)
        return text(key, 1);
    if (pending_size < 2)
        return 0;
    if (pending[1] < 0x31) // broken character, as no code page has such a second byte: drop its first byte
        return 1;
    return text(key, 2);
}

int KeyReader::giveUp(Key &key) const // nothing more arrived: what to make of `pending`
{
    if (style == OS_KEYS_VT100 && pending[0] == 0x1B) {
        if (pending_size > 1)
            return pending_size; // an unfinished escape sequence: drop it
        key.kind = Kind::Cancel; // the Esc key itself
        return 1;
    }
    if (style == OS_KEYS_CONIO && pending[0] == 0xE0 && os.char_size(0xE0) < 2)
        return text(key, 1); // 0xE0 typed as a character in a single-byte code page
    return 1; // an unfinished character or key: drop its first byte
}

int KeyReader::text(Key &key, const int size) const // the first `size` pending bytes, 1..4
{
    const int capacity = static_cast<int>(sizeof key.text);
    const int n = size < 1 ? 1 : size > capacity ? capacity : size;

    key.kind = Kind::Text;
    key.size = n;
    for (int i = 0; i < n; i++)
        key.text[i] = static_cast<char>(pending[i]);
    return n;
}

void KeyReader::drop(const int count)
{
    std::memmove(pending, pending + count, static_cast<std::size_t>(pending_size - count));
    pending_size -= count;
}

IO::IO(const int key_style)
    : buffer{ }, cursor{ 0 }, theend{ 0 }, drawn{ 0 }, prompt{ nullptr }, keys{ key_style }
{
}

void IO::setPrompt(const Prompt prompt)
{
    this->prompt = prompt;
    this->newline(); // what was typed so far is dropped, so the next line must not start over it
    this->clear();
}

bool IO::runPrompt()
{
    const KeyReader::Key key = keys.poll();
    return key.kind != KeyReader::Kind::None && takeKey(key);
}

bool IO::takeKey(const KeyReader::Key &key)
{
    typedef KeyReader::Kind Kind;

    switch (key.kind) {
    case Kind::Text:
        if (theend + key.size > CAPACITY) // the line is full
            return false;
        std::memmove(buffer + cursor + key.size, buffer + cursor, static_cast<std::size_t>(theend - cursor + 1));
        std::memcpy(buffer + cursor, key.text, static_cast<std::size_t>(key.size));
        cursor += key.size;
        theend += key.size;
        break;
    case Kind::Left:
        if (cursor > 0)
            cursor = charStartBefore(cursor);
        break;
    case Kind::Right:
        if (cursor < theend)
            cursor += charSizeAt(cursor);
        break;
    case Kind::Home:
        cursor = 0;
        break;
    case Kind::End:
        cursor = theend;
        break;
    case Kind::Backspace:
        if (cursor > 0) {
            const int from = charStartBefore(cursor);
            erase(from, cursor);
            cursor = from;
        }
        break;
    case Kind::Delete:
        if (cursor < theend)
            erase(cursor, cursor + charSizeAt(cursor));
        break;
    case Kind::Enter: {
        char line[CAPACITY + 1];
        std::memcpy(line, buffer, sizeof line);
        newline();
        clear(); // before the prompt, which may throw, set another prompt or read a line itself
        if (prompt != nullptr)
            prompt(line);
        return true;
    }
    case Kind::Cancel:
        newline();
        clear();
        if (prompt != nullptr)
            prompt(nullptr);
        return true;
    case Kind::None:
        return false;
    }
    print();
    return false;
}

// Blanks what the last redraw showed, writes the whole line, then returns to the start
// and writes the part before the caret again, which leaves the caret in place. Only '\r'
// and spaces are used, so any terminal will do, and no columns are counted, so
// multi-byte characters are fine (none takes more columns than it has bytes).
void IO::print()
{
    char out[3 * CAPACITY + 3];
    int n = 0;

    out[n++] = '\r';
    for (int i = 0; i < drawn; i++)
        out[n++] = ' ';
    out[n++] = '\r';
    for (int i = 0; i < theend; i++)
        out[n++] = buffer[i];
    out[n++] = '\r';
    for (int i = 0; i < cursor; i++)
        out[n++] = buffer[i];
    os.write(out, static_cast<std::size_t>(n));
    drawn = theend;
}

void IO::clear()
{
    std::memset(buffer, 0, sizeof buffer);
    cursor = 0;
    theend = 0;
    drawn = 0;
}

void IO::newline() // leaves the line the user typed on, if it shows anything
{
    if (drawn > 0)
        writeText(os.newline);
    drawn = 0;
}

int IO::charSizeAt(const int i) const // bytes of the character that starts at i
{
    const int size = os.char_size(static_cast<unsigned char>(buffer[i]));
    if (size < 1)
        return 1;
    return i + size <= theend ? size : theend - i;
}

int IO::charStartBefore(const int i) const // start of the character that ends at i
{
    int at = 0, start = 0;
    while (at < i) {
        start = at;
        at += charSizeAt(at);
    }
    return start;
}

void IO::erase(const int from, const int to)
{
    std::memmove(buffer + from, buffer + to, static_cast<std::size_t>(theend - to + 1));
    theend -= to - from;
}

SerialPrinter::SerialPrinter(SerialPrinter &&other)
    : msg_prefix{ other.msg_prefix }, mknewline{ other.mknewline }
{
    other.mknewline = false;
}

SerialPrinter::SerialPrinter(const char *const prefix)
    : msg_prefix{ prefix }, mknewline{ false }
{
}

SerialPrinter::SerialPrinter(const char *const prefix, const bool lend)
    : msg_prefix{ prefix }, mknewline{ lend }
{
}

SerialPrinter::~SerialPrinter()
{
    if (mknewline) { // the last printer of a statement ends the line
        writeText(os.newline);
        if (os.line_delay_ms > 0)
            os.delay(os.line_delay_ms);
    }
}

void SerialPrinter::trick()
{
    mknewline = false;
    if (msg_prefix != nullptr)
        writeText(msg_prefix);
}

SerialPrinter SerialPrinter::operator<<(const bool b)
{
    trick();
    writeText(b ? "true" : "false");
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const SerialPrinter::byte x)
{
    const char hex[4] = { '0', 'x', hex2char(x / 16), hex2char(x % 16) };

    trick();
    os.write(hex, sizeof hex);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const int n)
{
    trick();
    writeSigned(n);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const unsigned int n)
{
    trick();
    writeUnsigned(n);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const long n)
{
    trick();
    writeSigned(n);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const unsigned long n)
{
    trick();
    writeUnsigned(n);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const long long n)
{
    trick();
    writeSigned(n);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const unsigned long long n)
{
    trick();
    writeUnsigned(n);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const char *const s)
{
    trick();
    writeText(s != nullptr ? s : "(null)");
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const char c)
{
    trick();
    os.write(&c, 1);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const double v)
{
    char text[32];
    const int n = std::snprintf(text, sizeof text, "%g", v);

    trick();
    if (n > 0)
        os.write(text, static_cast<std::size_t>(n) < sizeof text ? static_cast<std::size_t>(n) : sizeof text - 1);
    return SerialPrinter{ nullptr, true };
}

SerialPrinter SerialPrinter::operator<<(const String &s)
{
    trick();
    os.write(s.data(), s.size());
    return SerialPrinter{ nullptr, true };
}

#ifndef SCRATCH_BOARD
SerialPrinter SerialPrinter::operator<<(const std::stringstream &ss)
{
    const String s = ss.str();

    trick();
    os.write(s.data(), s.size());
    return SerialPrinter{ nullptr, true };
}
#endif
