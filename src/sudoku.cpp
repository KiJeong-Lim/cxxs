#include "scratch.hpp"

// The grid is 9x9: cell c = 9 * row + column. Its units are the 9 rows, the 9 columns
// and the 9 boxes of 3x3 cells, and a digit appears once in each unit.

namespace
{
    constexpr int SIDE = 9;
    constexpr int CELLS = SIDE * SIDE;
    constexpr int UNITS = 3 * SIDE;
    constexpr int PEERS = 20; // the other cells of a cell's row, column and box

    typedef unsigned int Mask; // bit d - 1 set: the digit d is still possible
    constexpr Mask ALL = (1u << SIDE) - 1;

    Mask bit(const int d)
    {
        return 1u << (d - 1);
    }

    int countDigits(Mask mask)
    {
        int count = 0;

        for (; mask != 0; mask &= mask - 1)
            count++;
        return count;
    }

    int lowestDigit(const Mask mask)
    {
        int d = 1;

        while (!(mask & bit(d)))
            d++;
        return d;
    }

    int boxOf(const int cell)
    {
        return 3 * (cell / SIDE / 3) + cell % SIDE / 3;
    }

    struct Layout {
        int unit[UNITS][SIDE]; // rows 0..8, columns 9..17, boxes 18..26
        int peers[CELLS][PEERS];
        Layout()
        {
            int filled[UNITS] = { };

            for (int c = 0; c < CELLS; c++) {
                const int of[3] = { c / SIDE, SIDE + c % SIDE, 2 * SIDE + boxOf(c) };
                for (const int u : of)
                    unit[u][filled[u]++] = c;
            }
            for (int c = 0; c < CELLS; c++) {
                int count = 0;
                for (int p = 0; p < CELLS; p++)
                    if (p != c && (p / SIDE == c / SIDE || p % SIDE == c % SIDE || boxOf(p) == boxOf(c)))
                        peers[c][count++] = p;
            }
        }
    };

    const Layout LAYOUT{ };

    struct Grid {
        int digit[CELLS];    // 0 while the cell is open
        Mask allowed[CELLS]; // the digits still possible; one bit once the cell has a digit
    };

    // Puts d in the cell and follows up: d leaves the candidates of the cell's 20 peers,
    // and a peer left with one candidate takes it the same way (a naked single). False
    // if a cell is left with no candidate.
    bool place(Grid &grid, const int cell, const int d)
    {
        int todo_cell[CELLS + 1], todo_digit[CELLS + 1], size = 0; // a cell is queued at most once

        todo_cell[size] = cell;
        todo_digit[size++] = d;
        while (size > 0) {
            size--;
            const int c = todo_cell[size], x = todo_digit[size];

            if (grid.digit[c] != 0 || !(grid.allowed[c] & bit(x)))
                return false;
            grid.digit[c] = x;
            grid.allowed[c] = bit(x);
            for (const int p : LAYOUT.peers[c])
                if (grid.allowed[p] & bit(x)) {
                    grid.allowed[p] &= ~bit(x);
                    if (grid.allowed[p] == 0)
                        return false;
                    if (countDigits(grid.allowed[p]) == 1) {
                        todo_cell[size] = p;
                        todo_digit[size++] = lowestDigit(grid.allowed[p]);
                    }
                }
        }
        return true;
    }

    // Hidden singles: a digit with one place left in a unit goes there. Repeats until
    // nothing changes. False if a digit has no place left in some unit.
    bool settle(Grid &grid)
    {
        bool changed = true;

        while (changed) {
            changed = false;
            for (const auto &unit : LAYOUT.unit) {
                Mask once = 0, twice = 0; // digits possible in one cell of the unit, in more
                for (const int c : unit) {
                    twice |= once & grid.allowed[c];
                    once |= grid.allowed[c];
                }
                if (once != ALL)
                    return false;
                for (const int c : unit) {
                    const Mask single = grid.allowed[c] & ~twice;
                    if (grid.digit[c] == 0 && single != 0) {
                        if (countDigits(single) > 1 || !place(grid, c, lowestDigit(single)))
                            return false; // two digits left with only this cell, or a contradiction
                        changed = true;
                    }
                }
            }
        }
        return true;
    }

    // Depth-first search: settle the grid, then try each candidate of the open cell with
    // the fewest. Every solution lies under exactly one candidate, so this finds each
    // solution once; it stops at the second.
    struct Search {
        Array<Array<int>> found;
        std::size_t guesses;

        void run(Grid grid)
        {
            int best = -1, fewest = SIDE + 1;

            if (!settle(grid))
                return;
            for (int c = 0; c < CELLS; c++)
                if (grid.digit[c] == 0 && countDigits(grid.allowed[c]) < fewest) {
                    best = c;
                    fewest = countDigits(grid.allowed[c]);
                }
            if (best < 0) { // every cell has a digit, and no unit has one twice
                found.push_back(Array<int>(grid.digit, grid.digit + CELLS));
                return;
            }
            for (int d = 1; d <= SIDE && found.size() < 2; d++)
                if (grid.allowed[best] & bit(d)) {
                    Grid next = grid;
                    guesses++;
                    if (place(next, best, d))
                        run(next);
                }
        }
    };

    String puzzleError(const String &what)
    {
        return "***Sudoku::scanPuzzle(): " + what + "...\n";
    }

    String lineError(const int line, const String &what)
    {
        std::stringstream res{ };

        res << "line " << line << ": " << what;
        return puzzleError(res.str());
    }
}

void scratch::sudoku()
{
    const String file_name = scratch::askFileName("Enter the file name of the sudoku: ");

    try {
        const auto puzzle = Sudoku::scanPuzzle(file_name.c_str());
        const auto result = puzzle.solve();

        std::cout << std::endl;
        std::cout << puzzle.show();
        std::cout << std::endl;
        switch (result.verdict) {
        case Sudoku::Verdict::none:
            std::cout << "the puzzle has no solution...\n";
            break;
        case Sudoku::Verdict::multiple:
            std::cout << "The puzzle has more than one solution. Two of them:\n\n";
            std::cout << Sudoku::show(result.solutions[0]) << '\n';
            std::cout << Sudoku::show(result.solutions[1]);
            break;
        case Sudoku::Verdict::unique:
            std::cout << Sudoku::show(result.solutions[0]) << '\n';
            std::cout << "This is the only solution.";
            if (result.open_cells > 0)
                std::cout << " Singles alone left " << result.open_cells << " cells open; the search made " << result.guesses << " guesses.";
            std::cout << '\n';
            break;
        }
    }
    catch (const Sudoku::Exception &e) {
        std::cout << e.what();
        std::cout << "Abort...\n";
    }
    catch (const std::exception &) {
        std::cout << "Abort...\n";
    }
}

Sudoku::Exception::Exception(const char *const err_msg)
    : err_msg{ err_msg }
{
}

Sudoku::Exception::Exception(const String &err_msg)
    : err_msg{ err_msg }
{
}

Sudoku::Sudoku(const Array<int> &cells)
    : cells{ cells }
{
}

Sudoku Sudoku::scanPuzzle(const char *const file_name)
{
    std::ifstream file{ };

    if (*file_name == '\0')
        throw Exception{ puzzleError("no file name") };
    file.open(file_name, std::ios::in);
    if (!file.is_open())
        throw Exception{ puzzleError("cannot open \"" + String{ file_name } + "\"") };
    return readPuzzle(file);
}

// The 81 cells row by row: a digit 1 to 9 for a clue, and . or 0 for an empty cell.
// Spaces, tabs and | - + (to draw the boxes) are skipped, so the cells can be on nine
// lines, as show() writes them, or on one; a line that starts with # is a comment.
// An example is in etc/sudoku1.txt.
Sudoku Sudoku::readPuzzle(std::istream &in)
{
    Array<int> cells{ }, line_of{ }; // line_of[c]: the file line of cell c
    LineReader reader{ in };
    String line{ };

    if (reader.isUtf16())
        throw Exception{ puzzleError("the file is UTF-16 text; save it as ANSI or UTF-8") };
    while (reader.next(line)) {
        if (!line.empty() && line[0] == '#')
            continue;
        for (const char ch : line) {
            if (ch == ' ' || ch == '\t' || ch == '|' || ch == '-' || ch == '+')
                continue;
            if (ch != '.' && (ch < '0' || ch > '9')) {
                const bool shown = (ch > ' ' && ch < 0x7F);
                throw Exception{ lineError(reader.number(), (shown ? "\"" + String(1, ch) + "\" is" : String{ "a character that is" }) + " not a digit or . (an empty cell)") };
            }
            if (cells.size() == static_cast<std::size_t>(CELLS))
                throw Exception{ lineError(reader.number(), "more than 81 cells") };
            cells.push_back(ch == '.' ? 0 : ch - '0');
            line_of.push_back(reader.number());
        }
    }
    if (cells.size() < static_cast<std::size_t>(CELLS)) {
        std::stringstream what{ };
        what << "the file has " << cells.size() << " cells, but a sudoku has 81";
        throw Exception{ puzzleError(what.str()) };
    }
    for (int c = 0; c < CELLS; c++)
        for (int p = 0; p < c && cells[c] != 0; p++)
            if (cells[p] == cells[c] && (p / SIDE == c / SIDE || p % SIDE == c % SIDE || boxOf(p) == boxOf(c))) {
                std::stringstream what{ };
                what << cells[c] << " at row " << c / SIDE + 1 << ", column " << c % SIDE + 1 << " is already in ";
                if (p / SIDE == c / SIDE)
                    what << "row " << c / SIDE + 1;
                else if (p % SIDE == c % SIDE)
                    what << "column " << c % SIDE + 1;
                else
                    what << "its box";
                what << " (line " << line_of[p] << ")";
                throw Exception{ lineError(line_of[c], what.str()) };
            }
    return Sudoku{ cells };
}

bool Sudoku::isWellFormed() const
{
    if (cells.size() != static_cast<std::size_t>(CELLS))
        return false;
    for (int c = 0; c < CELLS; c++) {
        if (cells[c] < 0 || cells[c] > SIDE)
            return false;
        for (const int p : LAYOUT.peers[c])
            if (cells[c] != 0 && cells[p] == cells[c])
                return false;
    }
    return true;
}

// Places the clues, then searches: see Search. Singles (naked and hidden) are the two
// rules that fill in a cell without guessing; open_cells counts what they leave.
Sudoku::Result Sudoku::solve() const
{
    Result result{ Verdict::none, Array<Array<int>>{ }, 0, 0 };
    Search search{ Array<Array<int>>{ }, 0 };
    Grid grid{ };

    if (!isWellFormed())
        throw Exception{ "***Sudoku::solve(): puzzle ill-formed...\n" };
    for (int c = 0; c < CELLS; c++) {
        grid.digit[c] = 0;
        grid.allowed[c] = ALL;
    }
    for (int c = 0; c < CELLS; c++)
        if (cells[c] != 0 && grid.digit[c] != cells[c] && !place(grid, c, cells[c]))
            return result;
    if (!settle(grid))
        return result;
    for (int c = 0; c < CELLS; c++)
        if (grid.digit[c] == 0)
            result.open_cells++;
    search.run(grid);
    result.solutions = search.found;
    result.guesses = search.guesses;
    if (!search.found.empty())
        result.verdict = (search.found.size() == 1 ? Verdict::unique : Verdict::multiple);
    return result;
}

String Sudoku::show() const
{
    return show(cells);
}

// Nine lines with the boxes drawn, which readPuzzle() reads back.
String Sudoku::show(const Array<int> &cells)
{
    std::stringstream res{ };

    if (cells.size() != static_cast<std::size_t>(CELLS))
        throw Exception{ "***Sudoku::show(): puzzle ill-formed...\n" };
    for (int r = 0; r < SIDE; r++) {
        if (r == 3 || r == 6)
            res << "------+-------+------\n";
        for (int c = 0; c < SIDE; c++) {
            const int d = cells[r * SIDE + c];
            if (c == 3 || c == 6)
                res << " |";
            res << (c == 0 ? "" : " ") << static_cast<char>(d == 0 ? '.' : '0' + d);
        }
        res << '\n';
    }
    return res.str();
}
