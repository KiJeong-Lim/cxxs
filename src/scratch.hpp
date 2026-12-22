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
            classic, // enumerate every placement of each line's clue; line logic only
            fast     // dynamic programming over (cell, block): O(length * blocks) per line,
                     // then a search over the cells that line logic leaves open
        };
        static constexpr std::size_t RESTART_UNIT = 50; // guesses
        enum class Verdict {
            unique,   // solutions() holds the only solution
            multiple, // solutions() holds two different solutions
            none,     // the puzzle has no solution
            unknown   // classic mode: line logic stopped with cells left open
        };
    private:
        struct Guess {
            std::size_t mark; // trail.size() before the guess
            std::size_t cell;
            Cell value;       // the value being tried
            bool retried;     // the other value was tried first
        };
        struct Probe {        // what trying a cell black and white decided, as of `at`
            std::size_t at;   // the clock then, or 0 if out of date
            std::size_t black_count;
            std::size_t white_count;
            Array<std::size_t> lines; // the lines the tries solved
        };
        const std::size_t m;
        const std::size_t n;
        const Array<Array<int>> rows;
        const Array<Array<int>> cols;
        Array<bool> row_dones;
        Array<bool> col_dones;
        Array<Cell> board;
        bool contradiction;
        const Mode mode;
        Array<std::size_t> trail;  // cells decided by solveLineFast() or a guess, in order
        Array<std::size_t> queue;  // lines to solve again: row i is i, column j is m + j
        Array<bool> queued;
        Array<Guess> guesses;
        Array<Array<Cell>> found;  // at most two solutions
        std::size_t open_cells;    // cells that line logic left open
        std::size_t guess_count;
        Array<Cell> probed;               // probe(): the cells the black try decided
        Array<std::size_t> probe_cells;   // probe(): those cells
        Array<std::size_t> agreed;        // probe(): cells both tries decided alike
        Array<Probe> probes;              // probe(): the last tries of each cell
        Array<std::size_t> line_changed;  // the clock when a cell of each line last changed
        Array<std::size_t> line_seen;     // noteLines(): lines already noted, by stamp
        std::size_t clock;
        std::size_t seen_stamp;
        bool randomize;                   // break ties between guesses at random
        unsigned long int random_state;
        std::size_t run_count;            // restart(): Knuth's (u, v)
        std::size_t run_length;
        std::size_t run_start;            // guess_count when the run began
        Array<std::size_t> line_whites;   // solveLineFast()'s buffers
        Array<unsigned char> line_fwd;
        Array<unsigned char> line_bwd;
        Array<int> line_black_cover;
        Array<unsigned char> line_white_ok;
        Array<std::size_t> line_lo;
        Array<std::size_t> line_hi;
    public:
        Solver() = delete;   // see Nonogram::mkSolver()
        String solve(void);  // run() and describe the result
        Verdict run(void);
        const Array<Array<Cell>> &solutions(void) const;
        std::size_t guessCount(void) const;
    private:
        friend class Nonogram; // mkSolver() checks the clues first: a block too long would be written past its line
        Solver(const Array<Array<int>> &rows, const Array<Array<int>> &cols, Mode mode);
        Verdict runOnce(void); // leaves the board and the search state as they end up
        Cell &at(std::size_t i, std::size_t j);
        bool traverseRow(std::size_t i);
        bool traverseCol(std::size_t j);
        bool traverseRowFast(std::size_t i);
        bool traverseColFast(std::size_t j);
        bool solveLineFast(const Array<int> &clue, std::size_t first, std::size_t step, std::size_t len);
        bool isLineDone(std::size_t first, std::size_t step, std::size_t len) const;
        Verdict search(void);
        bool searchFor(std::size_t budget);
        void restart(void);
        bool probe(std::size_t &best, Cell &value);
        bool isCurrent(const Probe &result) const;
        void noteLines(std::size_t mark, Probe &result);
        void touch(std::size_t from);
        unsigned long int nextRandom(void);
        bool propagate(void);
        bool backtrack(void);
        void decide(std::size_t cell, Cell value);
        void assign(std::size_t cell, Cell value);
        void undo(std::size_t mark);
        void enqueue(std::size_t line);
        String show(const Array<Cell> &cells) const;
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

class Sudoku {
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
    enum class Verdict {
        unique,   // solutions holds the only solution
        multiple, // solutions holds two different solutions
        none      // the puzzle has no solution
    };
    struct Result {
        Verdict verdict;
        Array<Array<int>> solutions;
        std::size_t open_cells; // cells that singles alone left open
        std::size_t guesses;
    };
private:
    Array<int> cells; // cells[9 * row + column]: 1 to 9, or 0 for an empty cell
public:
    Sudoku(const Array<int> &cells);
    Sudoku() = delete;
    ~Sudoku() = default;
    Sudoku(const Sudoku &other) = default;
    bool isWellFormed(void) const; // 81 cells of 0 to 9, and no digit twice in a row, column or box
    Result solve(void) const;
    String show(void) const;
    static String show(const Array<int> &cells);
    static Sudoku scanPuzzle(const char *file_name);
    static Sudoku readPuzzle(std::istream &in); // the contents of a puzzle file
};

// A board to fill with pentominoes, the 12 pieces of five squares joined edge to edge.
// Each piece can be rotated and turned over, and is used at most once.
class Pentomino {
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
    struct Result {
        std::size_t total;       // solutions
        std::size_t distinct;    // solutions, where those that a rotation or a reflection of
                                 // the board turns into each other count as one
        Array<String> first;     // the first one found: rows of letters, as in the puzzle
        std::size_t placements;  // the pieces that the search placed, with those it took back
    };
private:
    Array<String> rows; // rows[r][c]: '.' for a cell to fill, '*' for a hole, or the letter
                        // of the piece that must cover the cell
public:
    Pentomino(const Array<String> &rows);
    Pentomino() = delete;
    ~Pentomino() = default;
    Pentomino(const Pentomino &other) = default;
    bool isWellFormed(void) const; // rows of one length, and 5, 10, ... or 60 cells to fill
    Result solve(void) const;
    String show(void) const;
    static String show(const Array<String> &rows);
    static Pentomino scanPuzzle(const char *file_name);
    static Pentomino readPuzzle(std::istream &in); // the contents of a puzzle file
};

namespace scratch
{
    // Prints `prompt` and reads one line, the name of a file. Spaces inside the name are
    // kept; spaces around it are dropped, and so are quotes around it, as Windows adds
    // to a path copied with "Copy as path" or a file dragged into the console.
    String askFileName(const char *prompt);
    void solvenonogram(Nonogram::Solver::Mode mode = Nonogram::Solver::Mode::classic);
    void fifteenpuzzle(void);
    void sudoku(void);
    void pentomino(void);
    void main(void);
}

namespace test
{
    void heap(void);
}

#endif
