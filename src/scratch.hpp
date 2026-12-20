#ifndef SCRATCH_HPP
#define SCRATCH_HPP

#include <chrono>
#include <exception>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

#include "cscratch.h"

template<typename ELEM>
using Array = std::vector<ELEM>;

using String = std::string;

using Nat = std::size_t;

static inline
Nat len(const String &str)
{
    return str.length();
}

template<typename ELEM>
Nat len(const Array<ELEM> &vec)
{
    return vec.size();
}

template<typename ELEM, Nat SIZE>
constexpr Nat len(const ELEM (&)[SIZE]) noexcept
{
    return SIZE;
}

class IntegerHelper {
public:
    static Array<int> scanIntegers(const String &str);
    static String showIntegers(const Array<int> &nums);
};

class IO {
    char buffer[64];
    int cursor;
    int theend;
    char *result;
    void (*prompt)(const char *msg);
public:
    IO() = default;
    IO(const IO &other) = delete;
    ~IO() = default;
    void setPrompt(void (*prompt)(const char *msg));
    bool runPrompt(void);
    static int getc(void);
private:
    bool takech(int ch);
    void print(void) const;
    void clear(void);
    void sync(char *&msg) const;
};

class Nonogram {
public:
    class Exception : public std::exception {
    private:
        String err_msg;
    public:
        Exception(const char *err_msg);
        ~Exception() = default;
        Exception(const Exception &other) = default;
        const char *what(void) const noexcept override
        {
            return err_msg.c_str();
        }
    };
    class Solver {
    public:
        typedef int Cell;
        static constexpr Cell BOTHPOSSIBLE = 0;
        static constexpr Cell WHITE = 1;
        static constexpr Cell BLACK = 2;
        static constexpr Cell INDETERMINED = 3;
        enum class Mode {
            classic, // enumerate every placement of each line's clue
            fast     // dynamic programming over (cell, block): O(length * blocks) per line
        };
    private:
        const std::size_t m;
        const std::size_t n;
        const Array<Array<int>> rows;
        const Array<Array<int>> cols;
        Array<bool> row_dones;
        Array<bool> col_dones;
        Array<Cell> board;
        bool contradiction;
        const Mode mode;
    public:
        Solver(const Array<Array<int>> &rows, const Array<Array<int>> &cols, Mode mode = Mode::classic);
        Solver() = delete;
        String solve(void);
    private:
        Cell &at(std::size_t i, std::size_t j);
        bool traverseRow(std::size_t i);
        bool traverseCol(std::size_t j);
        bool traverseRowFast(std::size_t i);
        bool traverseColFast(std::size_t j);
        bool solveLineFast(const Array<int> &clue, std::size_t first, std::size_t step, std::size_t len);
        bool isLineDone(std::size_t first, std::size_t step, std::size_t len) const;
    };
private:
    Array<Array<int>> rows;
    Array<Array<int>> cols;
public:
    Nonogram(const Array<Array<int>> &rows, const Array<Array<int>> &cols);
    Nonogram() = delete;
    ~Nonogram() = default;
    Nonogram(const Nonogram &other) = default;
    bool isWellFormed(void) const;
    Solver mkSolver(Solver::Mode mode = Solver::Mode::classic) const;
    static Nonogram scanPuzzle(const char *file_name);
};

class FifteenPuzzle {
public:
    class Exception : public std::exception {
    private:
        String err_msg;
    public:
        Exception(const char *err_msg);
        ~Exception() = default;
        Exception(const Exception &other) = default;
        const char *what(void) const noexcept override
        {
            return err_msg.c_str();
        }
    };
private:
    Array<int> tiles; // tiles[4 * row + column], 0 is the blank
public:
    FifteenPuzzle(const Array<int> &tiles);
    FifteenPuzzle() = delete;
    ~FifteenPuzzle() = default;
    FifteenPuzzle(const FifteenPuzzle &other) = default;
    bool isWellFormed(void) const;
    bool isSolvable(void) const;
    Array<int> solve(void) const; // a shortest list of the tiles to slide into the blank
    String show(void) const;
    static FifteenPuzzle scanPuzzle(const char *file_name);
};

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
    SerialPrinter operator<<(const char *s);
    SerialPrinter operator<<(char c);
    SerialPrinter operator<<(double v);
    SerialPrinter operator<<(const String &s);
    SerialPrinter operator<<(const std::stringstream &ss);
private:
    SerialPrinter(const char *prefix, bool lend);
    void trick();
};

namespace scratch
{
    extern SerialPrinter sout;
    extern SerialPrinter serr;
    void solvenonogram(Nonogram::Solver::Mode mode = Nonogram::Solver::Mode::classic);
    void fifteenpuzzle(void);
    void main(void);
}

namespace test
{
    void io(void);
    void heap(void);
    void serialprinter(void);
    void foo(void);
}

#endif
