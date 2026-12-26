#ifndef IO_HPP
#define IO_HPP

// Console input and output on top of the HAL in cscratch.h. Nothing here needs
// iostreams, and the line editor uses no heap memory, so this header and io.cpp can be
// built for a board (define SCRATCH_BOARD and link cscratch_board.c).

#include <string>

#ifndef SCRATCH_BOARD
#include <iosfwd>
#endif

#include "cscratch.h"

using String = std::string;

// Turns the console's input bytes into keys. poll() never waits: it only reads bytes
// that os.kbhit() reports, and keeps an unfinished escape sequence or multi-byte
// character until the rest arrives or a short timeout passes.
//   OS_KEYS_VT100: arrows and Home/End/Delete as ESC [ ... or ESC O ... sequences,
//                  Backspace as 0x08 or 0x7F, text in UTF-8.
//   OS_KEYS_CONIO: 0x00 or 0xE0 followed by a key code, text in the console code page,
//                  which can be UTF-8.
class KeyReader {
public:
    enum class Kind { None, Text, Left, Right, Home, End, Delete, Backspace, Enter, Cancel };
    struct Key {
        Kind kind;
        int size;     // Kind::Text: number of bytes in `text`
        char text[4]; // Kind::Text: one character
    };
    explicit KeyReader(int style = os.keys);
    Key poll(void); // Kind::None while no complete key has arrived
private:
    enum : int { PENDING_MAX = 16, TIMEOUT_MS = 50, BYTES_PER_POLL = 32 };
    int style;
    unsigned char pending[PENDING_MAX];
    int pending_size;
    unsigned long int pending_since; // when the last byte came: a slow line can take 33 ms for each
    bool after_cr;
    int decode(Key &key);
    int decodeVt100(Key &key) const;
    int decodeConio(Key &key) const;
    int decodeUtf8(Key &key) const;
    int giveUp(Key &key) const;
    int text(Key &key, int size) const;
    void drop(int count);
};

// A one-line editor: type, move with Left/Right/Home/End, erase with Backspace/Delete,
// submit with Enter, cancel with Esc (or Ctrl+C). runPrompt() handles at most one key
// per call and never waits, so a main loop can call it between other work.
class IO {
public:
    typedef void (*Prompt)(const char *line); // line is nullptr when the user cancels; else it lasts until the prompt returns
    explicit IO(int key_style = os.keys);
    IO(const IO &other) = delete;
    ~IO() = default;
    void setPrompt(Prompt prompt);
    bool runPrompt(void); // true when a line was submitted or cancelled
private:
    enum : int { CAPACITY = 63 }; // bytes, not counting the terminating '\0'
    char buffer[CAPACITY + 1];
    int cursor; // byte offset of the caret, always at the start of a character
    int theend; // number of bytes in the line
    int drawn;  // bytes shown by the last redraw
    Prompt prompt;
    KeyReader keys;
    bool takeKey(const KeyReader::Key &key);
    void print(void);
    void clear(void);
    void newline(void);
    int charSizeAt(int i) const;
    int charStartBefore(int i) const;
    void erase(int from, int to);
};

// One line per statement: `scratch::sout << "x = " << x;` writes the prefix, the items
// and os.newline, then pauses os.line_delay_ms. An unsigned char is written in hex
// (0x41), like a register value; other integers in decimal.
class SerialPrinter {
    typedef unsigned char byte;
    const char *const msg_prefix;
    bool mknewline;
public:
    SerialPrinter() = delete;
    SerialPrinter(const SerialPrinter &other) = delete;
    ~SerialPrinter();
    SerialPrinter(SerialPrinter &&other);
    SerialPrinter(const char *prefix);
    SerialPrinter operator<<(bool b);
    SerialPrinter operator<<(byte x);
    SerialPrinter operator<<(int n);
    SerialPrinter operator<<(unsigned int n);
    SerialPrinter operator<<(long n);
    SerialPrinter operator<<(unsigned long n);
    SerialPrinter operator<<(long long n);
    SerialPrinter operator<<(unsigned long long n);
    SerialPrinter operator<<(const char *s);
    SerialPrinter operator<<(char c);
    SerialPrinter operator<<(double v);
    SerialPrinter operator<<(const String &s);
#ifndef SCRATCH_BOARD
    SerialPrinter operator<<(const std::stringstream &ss);
#endif
private:
    SerialPrinter(const char *prefix, bool lend);
    void trick();
};

namespace scratch
{
    extern SerialPrinter sout;
    extern SerialPrinter serr;
}

namespace test
{
    void io(void);
    void serialprinter(void);
    void lcd(void); // in io.cpp; the printer itself is in pprinters.hpp
}

#endif
