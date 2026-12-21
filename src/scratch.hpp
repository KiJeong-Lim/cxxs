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
#include "io.hpp"

template<typename ELEM>
using Array = std::vector<ELEM>;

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
    // The whole numbers in str, separated by spaces or tabs. A token that is not a whole
    // number in the range of int, such as "2,2" or "x", throws std::invalid_argument with
    // the token as what(): no token is skipped or read only in part.
    static Array<int> scanIntegers(const String &str);
    static String showIntegers(const Array<int> &nums);
};

class StringHelper {
public:
    static String trim(const String &str); // str without the spaces, tabs, '\r' and '\n' at both ends
};

// Reads a text file line by line for the puzzle parsers. Every line comes trimmed, so
// spaces at the end of a line and the '\r' of a Windows line end read on Linux do not
// matter, and a UTF-8 byte order mark at the start of the file is dropped.
class LineReader {
private:
    std::istream &in;
    String first; // read ahead by the constructor, to look for a byte order mark
    bool first_pending;
    bool utf16;
    int count;
public:
    explicit LineReader(std::istream &in);
    LineReader(const LineReader &other) = delete;
    bool isUtf16(void) const; // the file starts with a UTF-16 byte order mark
    bool next(String &line);  // false at the end of the file
    int number(void) const;   // the number of the line last read, counting from 1
};

class Nonogram {
public:
    class Exception : public std::exception {
    private:
        String err_msg;
    public:
        Exception(const char *err_msg);
        Exception(const String &err_msg);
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
        Array<std::size_t> line_whites;   // solveLineFast()'s buffers
        Array<unsigned char> line_fwd;
        Array<unsigned char> line_bwd;
        Array<int> line_black_cover;
        Array<unsigned char> line_white_ok;
        Array<std::size_t> line_lo;
        Array<std::size_t> line_hi;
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
    static Nonogram readPuzzle(std::istream &in); // the contents of a puzzle file
};

class FifteenPuzzle {
public:
    class Exception : public std::exception {
    private:
        String err_msg;
    public:
        Exception(const char *err_msg);
        Exception(const String &err_msg);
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
    static FifteenPuzzle readPuzzle(std::istream &in); // the contents of a puzzle file
};

namespace scratch
{
    // Prints `prompt` and reads one line, the name of a file. Spaces inside the name are
    // kept; spaces around it are dropped, and so are quotes around it, as Windows adds
    // to a path copied with "Copy as path" or a file dragged into the console.
    String askFileName(const char *prompt);
    void solvenonogram(Nonogram::Solver::Mode mode = Nonogram::Solver::Mode::classic);
    void fifteenpuzzle(void);
    void main(void);
}

namespace test
{
    void heap(void);
}

#endif
