#include "scratch.hpp"
#include "exactcover.hpp"

#include <algorithm>
#include <climits>

namespace
{
    constexpr char OPEN = '.'; // a cell to fill
    constexpr char HOLE = '*';
    constexpr int PIECE_COUNT = 12;
    constexpr int PIECE_CELLS = 5;

    struct Piece {
        char letter;         // the letter it looks like
        const char *drawing; // its rows, with a / between them
    };

    const Piece PIECES[PIECE_COUNT] = {
        { 'F', ".##/##./.#." },
        { 'I', "#####" },
        { 'L', "#./#./#./##" },
        { 'N', ".#/.#/##/#." },
        { 'P', "##/##/#." },
        { 'T', "###/.#./.#." },
        { 'U', "#.#/###" },
        { 'V', "#../#../###" },
        { 'W', "#../##./.##" },
        { 'X', ".#./###/.#." },
        { 'Y', ".#/##/.#/.#" },
        { 'Z', "##./.#./.##" },
    };

    typedef std::pair<int, int> Cell; // row, column
    typedef Array<Cell> Cells;        // in reading order: row by row, each from left to right

    String pieceLetters()
    {
        String res{ };

        for (const Piece &piece : PIECES)
            res += piece.letter;
        return res;
    }

    bool isPiece(const char ch)
    {
        return pieceLetters().find(ch) != String::npos;
    }

    // The square grid has 8 symmetries, the rotations and the reflections: t is one of
    // them, from 0 to 7, and 0 leaves everything where it is.
    constexpr int SYMMETRIES = 8;

    Cell turn(const Cell &cell, const int t)
    {
        const int r = (t & 1 ? -cell.first : cell.first), c = (t & 2 ? -cell.second : cell.second);

        return t & 4 ? Cell{ c, r } : Cell{ r, c };
    }

    // Turns the cells, in the order they come, and moves them to the top left: the first
    // row and the first column with a cell become row 0 and column 0.
    Cells turn(const Cells &cells, const int t)
    {
        Cells res{ };
        int top = INT_MAX, left = INT_MAX;

        for (const Cell &cell : cells) {
            res.push_back(turn(cell, t));
            top = std::min(top, res.back().first);
            left = std::min(left, res.back().second);
        }
        for (Cell &cell : res)
            cell = Cell{ cell.first - top, cell.second - left };
        return res;
    }

    int indexOf(const Cells &cells, const Cell &cell) // -1 if it is not one of them
    {
        const auto at = std::lower_bound(cells.begin(), cells.end(), cell);

        return at != cells.end() && *at == cell ? static_cast<int>(at - cells.begin()) : -1;
    }

    // Every way to hold a piece: up to 8, fewer for one that looks the same after a turn.
    Array<Cells> orientations(const Piece &piece)
    {
        Cells cells{ };
        Array<Cells> res{ };
        int r = 0, c = 0;

        for (const char *p = piece.drawing; *p != '\0'; p++) {
            if (*p == '#')
                cells.push_back(Cell{ r, c });
            c = (*p == '/' ? 0 : c + 1);
            r += (*p == '/' ? 1 : 0);
        }
        for (int t = 0; t < SYMMETRIES; t++) {
            res.push_back(turn(cells, t));
            std::sort(res.back().begin(), res.back().end());
        }
        std::sort(res.begin(), res.end());
        res.erase(std::unique(res.begin(), res.end()), res.end());
        return res;
    }

    typedef Array<int> Place; // the cells that a piece covers, as indices into the cells of the board

    // Where the piece can go: on cells to fill, but none that is given to another piece.
    Array<Place> placesOf(const Piece &piece, const Cells &cells, const String &given)
    {
        Array<Place> res{ };

        for (const Cells &shape : orientations(piece))
            for (const Cell &start : cells) { // the first cell of the shape goes here
                Place place{ };
                for (const Cell &cell : shape) {
                    const int i = indexOf(cells, Cell{ start.first + cell.first - shape[0].first, start.second + cell.second - shape[0].second });
                    if (i >= 0 && (given[i] == OPEN || given[i] == piece.letter))
                        place.push_back(i);
                }
                if (place.size() == shape.size())
                    res.push_back(place);
            }
        return res;
    }

    // A symmetry of the board is a rotation or a reflection that leaves it as it is, its
    // holes and given letters included: cell i goes to cell symmetry[i].
    typedef Array<int> Symmetry;

    Array<Symmetry> symmetriesOf(const Cells &cells, const String &given) // without t = 0, which does nothing
    {
        const Cells board = turn(cells, 0);
        Array<Symmetry> res{ };

        for (int t = 1; t < SYMMETRIES; t++) {
            Symmetry symmetry{ };
            for (const Cell &cell : turn(cells, t)) {
                const int i = indexOf(board, cell);
                if (i < 0 || given[i] != given[symmetry.size()])
                    break;
                symmetry.push_back(i);
            }
            if (symmetry.size() == cells.size())
                res.push_back(symmetry);
        }
        return res;
    }

    // Whether the place comes first among those that the symmetries turn it into.
    bool isFirst(const Place &place, const Array<Symmetry> &symmetries)
    {
        for (const Symmetry &symmetry : symmetries) {
            Place turned{ };
            for (const int i : place)
                turned.push_back(symmetry[i]);
            std::sort(turned.begin(), turned.end());
            if (turned < place)
                return false;
        }
        return true;
    }

    // letters: the piece in each cell of a solution. Returns how many solutions the
    // symmetries make of it, itself included; or 0 if one of them has `mark` in the same
    // place as this one and comes before it, as then that one is counted instead.
    std::size_t countTurned(const String &letters, const char mark, const Array<Symmetry> &symmetries)
    {
        std::size_t same = 1; // the symmetries that leave the solution as it is

        for (const Symmetry &symmetry : symmetries) {
            String turned = letters;
            bool stays = true; // mark does
            for (std::size_t i = 0; i < letters.size(); i++) {
                turned[symmetry[i]] = letters[i];
                stays = stays && (letters[i] != mark || letters[symmetry[i]] == mark);
            }
            if (turned == letters)
                same++;
            else if (stays && turned < letters)
                return 0;
        }
        return (symmetries.size() + 1) / same;
    }

    String puzzleError(const String &what)
    {
        return "***Pentomino::scanPuzzle(): " + what + "...\n";
    }

    String lineError(const int line, const String &what)
    {
        std::stringstream res{ };

        res << "line " << line << ": " << what;
        return puzzleError(res.str());
    }
}

void scratch::pentomino()
{
    const String file_name = scratch::askFileName("Enter the file name of the pentomino board: ");

    try {
        const auto puzzle = Pentomino::scanPuzzle(file_name.c_str());

        std::cout << std::endl;
        std::cout << puzzle.show();
        std::cout << std::endl;
        std::cout << "Searching for every solution..." << std::endl;

        const auto result = puzzle.solve();

        if (result.total == 0)
            std::cout << "the puzzle has no solution...\n";
        else {
            if (result.total == 1)
                std::cout << "The puzzle has one solution:\n\n";
            else if (result.distinct == 1)
                std::cout << "The puzzle has one solution, not counting its rotations and reflections:\n\n";
            else {
                std::cout << "The puzzle has " << result.distinct << " solutions";
                if (result.total > result.distinct)
                    std::cout << ", or " << result.total << " with their rotations and reflections";
                std::cout << ".\nThe first one found:\n\n";
            }
            std::cout << Pentomino::show(result.first);
        }
        std::cout << "\nThe search placed a piece " << result.placements << (result.placements == 1 ? " time.\n" : " times.\n");
    }
    catch (const Pentomino::Exception &e) {
        std::cout << e.what();
        std::cout << "Abort...\n";
    }
    catch (const std::exception &) {
        std::cout << "Abort...\n";
    }
}

Pentomino::Exception::Exception(const char *const err_msg)
    : err_msg{ err_msg }
{
}

Pentomino::Exception::Exception(const String &err_msg)
    : err_msg{ err_msg }
{
}

Pentomino::Pentomino(const Array<String> &rows)
    : rows{ rows }
{
}

Pentomino Pentomino::scanPuzzle(const char *const file_name)
{
    std::ifstream file{ };

    if (*file_name == '\0')
        throw Exception{ puzzleError("no file name") };
    file.open(file_name, std::ios::in);
    if (!file.is_open())
        throw Exception{ puzzleError("cannot open \"" + String{ file_name } + "\"") };
    return readPuzzle(file);
}

// The board row by row: . for a cell to fill, * for a hole, and the letter of a piece for
// a cell that this piece must cover, to give the puzzle a start. Spaces, tabs and blank
// lines are skipped, and a line that starts with # is a comment. An example is in
// etc/pentomino2.txt.
Pentomino Pentomino::readPuzzle(std::istream &in)
{
    Array<String> rows{ };
    LineReader reader{ in };
    String line{ };
    int cells = 0, first_row = 0; // the cells to fill, and the line of the first row

    if (reader.isUtf16())
        throw Exception{ puzzleError("the file is UTF-16 text; save it as ANSI or UTF-8") };
    while (reader.next(line)) {
        String row{ };

        if (line.empty() || line[0] == '#')
            continue;
        for (const char ch : line) {
            if (ch == ' ' || ch == '\t')
                continue;
            if (ch != OPEN && ch != HOLE && !isPiece(ch)) {
                const bool shown = (ch > ' ' && ch < 0x7F);
                throw Exception{ lineError(reader.number(), (shown ? "\"" + String(1, ch) + "\" is" : String{ "a character that is" }) + " not . (a cell to fill), * (a hole) or one of the pieces " + pieceLetters()) };
            }
            row += ch;
            cells += (ch == HOLE ? 0 : 1);
        }
        if (rows.empty())
            first_row = reader.number();
        else if (row.size() != rows[0].size()) {
            std::stringstream what{ };
            what << "a row of " << row.size() << ", but the first row, on line " << first_row << ", has " << rows[0].size();
            throw Exception{ lineError(reader.number(), what.str()) };
        }
        rows.push_back(row);
    }
    if (cells == 0)
        throw Exception{ puzzleError("the file has no cells to fill") };
    if (cells % PIECE_CELLS != 0 || cells > PIECE_COUNT * PIECE_CELLS) {
        std::stringstream what{ };
        what << "the board has " << cells << " cells to fill, but ";
        if (cells > PIECE_COUNT * PIECE_CELLS)
            what << "the 12 pentominoes cover only 60";
        else
            what << "pentominoes cover 5 each";
        throw Exception{ puzzleError(what.str()) };
    }
    return Pentomino{ rows };
}

bool Pentomino::isWellFormed() const
{
    int cells = 0;

    for (const String &row : rows) {
        if (row.size() != rows[0].size())
            return false;
        for (const char ch : row) {
            if (ch != OPEN && ch != HOLE && !isPiece(ch))
                return false;
            cells += (ch == HOLE ? 0 : 1);
        }
    }
    return cells > 0 && cells % PIECE_CELLS == 0 && cells <= PIECE_COUNT * PIECE_CELLS;
}

// Filling the board is an exact cover problem: an option is a piece at one place, and its
// items are the cells it covers and the piece itself. The cells are primary items, as each
// of them must be covered. A piece is a secondary item, as it may be left out, unless the
// board needs every piece.
//
// The symmetries of the board turn solutions into solutions, so it is enough to find one of
// each kind and to count how many the symmetries make of it. The solutions are searched by
// the first piece they use, in the order of PIECES, and that piece gets only the places that
// are first among those they are turned into. This leaves one solution of each kind, or a
// few if a symmetry leaves that piece where it is: see countTurned().
Pentomino::Result Pentomino::solve() const
{
    Result result{ 0, 0, Array<String>{ }, 0 };
    Cells cells{ };
    String given{ }; // what the puzzle has in each cell: OPEN or a letter

    if (!isWellFormed())
        throw Exception{ "***Pentomino::solve(): puzzle ill-formed...\n" };
    for (std::size_t r = 0; r < rows.size(); r++)
        for (std::size_t c = 0; c < rows[r].size(); c++)
            if (rows[r][c] != HOLE) {
                cells.push_back(Cell{ static_cast<int>(r), static_cast<int>(c) });
                given += rows[r][c];
            }

    const int size = static_cast<int>(cells.size()), needed = size / PIECE_CELLS;
    const Array<Symmetry> symmetries = symmetriesOf(cells, given);

    for (int first = 0; first + needed <= PIECE_COUNT; first++) {
        // Item i is cells[i], and item size + k is the k-th piece from `first` on.
        const int usable = PIECE_COUNT - first;
        const int primary = size + (usable == needed ? usable : 1);
        ExactCover problem{ primary, size + usable - primary };
        Array<Array<int>> options{ };

        for (int k = 0; k < usable; k++)
            for (const Place &place : placesOf(PIECES[first + k], cells, given))
                if (k > 0 || isFirst(place, symmetries)) {
                    options.push_back(place);
                    options.back().push_back(size + k);
                    problem.addOption(options.back());
                }
        problem.solve([&](const Array<int> &chosen) {
            String letters = given;

            for (const int o : chosen)
                for (int i = 0; i < PIECE_CELLS; i++)
                    letters[options[o][i]] = PIECES[first + options[o][PIECE_CELLS] - size].letter;
            if (result.first.empty()) {
                result.first = rows;
                for (int i = 0; i < size; i++)
                    result.first[cells[i].first][cells[i].second] = letters[i];
            }
            const std::size_t count = countTurned(letters, PIECES[first].letter, symmetries);
            result.total += count;
            result.distinct += (count > 0 ? 1 : 0);
            return true;
        });
        result.placements += problem.choices();
    }
    return result;
}

String Pentomino::show() const
{
    return show(rows);
}

// The rows with a space between the cells, which readPuzzle() reads back.
String Pentomino::show(const Array<String> &rows)
{
    String res{ };

    for (const String &row : rows) {
        for (std::size_t c = 0; c < row.size(); c++) {
            if (c > 0)
                res += ' ';
            res += row[c];
        }
        res += '\n';
    }
    return res;
}
