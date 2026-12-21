#include "scratch.hpp"

#define DEBUG 1

void scratch::solvenonogram(const Nonogram::Solver::Mode mode)
{
    const String file_name = scratch::askFileName("Enter the file name of the Nonogram puzzle: ");

    try {
        auto puzzle = Nonogram::scanPuzzle(file_name.c_str());
        auto solver = puzzle.mkSolver(mode);
        auto solution = solver.solve();

        std::cout << std::endl;
        std::cout << solution;
    }
    catch (const Nonogram::Exception &e) {
        std::cout << e.what();
        std::cout << "Abort...\n";
    }
    catch (const std::exception &) {
        std::cout << "Abort...\n";
    }
}

Nonogram::Exception::Exception(const char *const err_msg)
    : err_msg{ err_msg }
{
}

Nonogram::Exception::Exception(const String &err_msg)
    : err_msg{ err_msg }
{
}

Nonogram::Nonogram(const Array<Array<int>> &rows, const Array<Array<int>> &cols)
    : rows{ rows }, cols{ cols }
{
}

namespace
{
    String puzzleError(const String &what)
    {
        return "***Nonogram::scanPuzzle(): " + what + "...\n";
    }

    String lineError(const int line, const String &what)
    {
        std::stringstream res{ };

        res << "line " << line << ": " << what;
        return puzzleError(res.str());
    }

    long long int cellsNeeded(const Array<int> &clue) // the blocks and one white cell between each two
    {
        long long int total = -1;

        if (clue.size() == 1 && clue[0] == 0)
            return 0;
        for (const int block : clue)
            total += block + 1;
        return total;
    }

    long long int blackCells(const Array<Array<int>> &clues)
    {
        long long int total = 0;

        for (const Array<int> &clue : clues)
            for (const int block : clue)
                total += block;
        return total;
    }
}

Nonogram Nonogram::scanPuzzle(const char *const file_name)
{
    std::ifstream file{ };

    if (*file_name == '\0')
        throw Exception{ puzzleError("no file name") };
    file.open(file_name, std::ios::in);
    if (!file.is_open())
        throw Exception{ puzzleError("cannot open \"" + String{ file_name } + "\"") };
    return readPuzzle(file);
}

// The format, with an example in etc/nonogrampuzzle1.txt:
//     rows
//     <the clue of each row, from the top>
//     cols
//     <the clue of each column, from the left>
//     end
// A clue gives the lengths of its blocks in order, separated by spaces; a line with no
// black cells has the clue 0. Blank lines are skipped, and lines before "rows" or after
// "end" are ignored. Every mistake is reported with its line number.
Nonogram Nonogram::readPuzzle(std::istream &in)
{
    static const char *const NAME[2] = { "row", "column" };
    static const char *const HEADER[3] = { "rows", "cols", "end" };
    Array<Array<int>> clues[2] = { { }, { } };
    Array<int> line_of[2] = { { }, { } }; // the file line of each clue
    LineReader reader{ in };
    String line{ };
    int part = -1; // -1: before "rows", 0: rows, 1: columns, 2: after "end"

    if (reader.isUtf16())
        throw Exception{ puzzleError("the file is UTF-16 text; save it as ANSI or UTF-8") };
    while (part < 2 && reader.next(line)) {
        if (line.empty())
            continue;
        if (part < 0) {
            if (line == HEADER[0])
                part = 0;
            continue;
        }
        if (line == HEADER[part + 1]) {
            if (clues[part].empty())
                throw Exception{ lineError(reader.number(), String{ "no " } + NAME[part] + " clues between \"" + HEADER[part] + "\" and \"" + HEADER[part + 1] + "\"") };
            part++;
            continue;
        }

        Array<int> clue{ };
        try {
            clue = IntegerHelper::scanIntegers(line);
        }
        catch (const std::invalid_argument &bad) {
            throw Exception{ lineError(reader.number(), "\"" + String{ bad.what() } + "\" is not a block length") };
        }
        for (const int block : clue) {
            if (block < 0)
                throw Exception{ lineError(reader.number(), "a block length cannot be negative") };
            if (block == 0 && clue.size() > 1)
                throw Exception{ lineError(reader.number(), "0 must stand alone: it is the clue of a line with no black cells") };
        }
        clues[part].push_back(clue);
        line_of[part].push_back(reader.number());
    }
    if (part < 2)
        throw Exception{ puzzleError(String{ "the file has no line \"" } + HEADER[part + 1] + "\"" + (part < 0 ? "" : String{ " after \"" } + HEADER[part] + "\"")) };

    for (int k = 0; k < 2; k++) {
        const long long int cells = static_cast<long long int>(clues[1 - k].size()); // a row has a cell for each column
        for (std::size_t i = 0; i < clues[k].size(); i++) {
            const long long int needed = cellsNeeded(clues[k][i]);
            if (needed > cells) {
                std::stringstream what{ };
                what << NAME[k] << ' ' << i + 1 << " needs " << needed << " cells, but a " << NAME[k] << " has " << cells;
                throw Exception{ lineError(line_of[k][i], what.str()) };
            }
        }
    }
    if (blackCells(clues[0]) != blackCells(clues[1])) {
        std::stringstream what{ };
        what << "the row clues add up to " << blackCells(clues[0]) << " black cells, but the column clues to " << blackCells(clues[1]);
        throw Exception{ puzzleError(what.str()) };
    }
    return Nonogram{ clues[0], clues[1] };
}

bool Nonogram::isWellFormed() const
{
    const std::size_t m = rows.size(), n = cols.size();
    int row_total = 0, col_total = 0;

    if (m == 0 || n == 0)
        return false;
    for (std::size_t i = 0; i < m; i++)
        if (rows[i].size() == 0)
            return false;
    for (std::size_t j = 0; j < n; j++)
        if (cols[j].size() == 0)
            return false;
    for (std::size_t i = 0; i < m; i++)
        if (rows[i][0] == 0) {
            if (rows[i].size() != 1)
                return false;
        }
        else {
            int t = 0;
            for (std::size_t k = 0; k < rows[i].size(); k++)
                if (rows[i][k] <= 0)
                    return false;
                else {
                    row_total += rows[i][k];
                    if (t == 0)
                        t = rows[i][k];
                    else
                        t += rows[i][k] + 1;
                }
            if (int2size_t(t) > n) // a row has n cells
                return false;
        }
    for (std::size_t j = 0; j < n; j++)
        if (cols[j][0] == 0) {
            if (cols[j].size() != 1)
                return false;
        }
        else {
            int t = 0;
            for (std::size_t k = 0; k < cols[j].size(); k++)
                if (cols[j][k] <= 0)
                    return false;
                else {
                    col_total += cols[j][k];
                    if (t == 0)
                        t = cols[j][k];
                    else
                        t += cols[j][k] + 1;
                }
            if (int2size_t(t) > m) // a column has m cells
                return false;
        }
    return row_total == col_total; // both count every black cell
}

Nonogram::Solver Nonogram::mkSolver(const Solver::Mode mode) const
{
    if (isWellFormed()) {
        Array<Array<int>> rows = this->rows, cols = this->cols;

        for (std::size_t i = 0; i < this->rows.size(); i++) {
            if (this->rows[i][0] == 0)
                rows[i] = Array<int>{ };
        }
        for (std::size_t j = 0; j < this->cols.size(); j++) {
            if (this->cols[j][0] == 0)
                cols[j] = Array<int>{ };
        }
        return Solver{ rows, cols, mode };
    }
    else
        throw Exception{ "***Nonogram::mkSolver(): puzzle ill-formed...\n" };
}

Nonogram::Solver::Solver(const Array<Array<int>> &rows, const Array<Array<int>> &cols, const Mode mode)
    : m{ rows.size() }, n{ cols.size() }, rows{ rows }, cols{ cols }, row_dones{ Array<bool>(m, false) }, col_dones{ Array<bool>(n, false) }, board{ Array<Cell>(m * n, Cell{ INDETERMINED }) }, contradiction{ false }, mode{ mode },
      line_whites{ }, line_fwd{ }, line_bwd{ }, line_black_cover{ }, line_white_ok{ }, line_lo{ }, line_hi{ }
{
    // Cell{ INDETERMINED } passes a copy: binding the static member itself to
    // vector's const reference would need an out-of-line definition before C++17.
}

std::string Nonogram::Solver::solve()
{
    bool has_changed = true, all_done = true;

    while (has_changed && !contradiction) {
        has_changed = false;
        for (std::size_t i = 0; i < m; i++)
            has_changed |= (mode == Mode::fast ? traverseRowFast(i) : traverseRow(i));
        for (std::size_t j = 0; j < n; j++)
            has_changed |= (mode == Mode::fast ? traverseColFast(j) : traverseCol(j));
    }

    if (contradiction)
        return std::string{ "the puzzle has no solution...\n" };

    for (std::size_t i = 0; i < m; i++)
        all_done &= row_dones[i];
    for (std::size_t j = 0; j < n; j++)
        all_done &= col_dones[j];

    if (all_done) {
        std::stringstream res{ };

        for (std::size_t i = 0; i < m; i++) {
            for (std::size_t j = 0; j < n; j++)
                switch (at(i, j)) {
                case BOTHPOSSIBLE:
                    res << '_';
                    break;
                case WHITE:
                    res << '.';
                    break;
                case BLACK:
                    res << '#';
                    break;
                case INDETERMINED:
                    res << '?';
                    break;
                default:
                    res << 'X';
                }
            res << '\n';
        }
        res << '\n';
        return res.str();
    }
    else
        return std::string{ "cannot solve the puzzle...\n" };
}

Nonogram::Solver::Cell &Nonogram::Solver::at(const std::size_t i, const std::size_t j)
{
    return board[i * n + j];
}

bool Nonogram::Solver::traverseRow(const std::size_t i)
{
    bool has_changed = false, all_done = true;

    if (!row_dones[i]) {
        const Array<int> &row = rows[i];
        int combo = 0, s = 0, t = 0;
        Cell *const line = new Cell [n], *const result = new Cell [n], **const ptr_list = new Cell *[row.size()];

        for (std::size_t j = 0; j < n; j++) {
            line[j] = WHITE;
            result[j] = INDETERMINED; // ANDed with every placement that fits
        }
        for (std::size_t k = 0; k < row.size(); k++)
            ptr_list[k] = nullptr;
        for (s = 0; t >= 0; s /= 2)
            switch (s) {
            case 0:
                combo++;
                if (int2size_t(t) == row.size()) {
                    bool decidable = true;
                    for (std::size_t j = 0; j < n; j++)
                        if ((line[j] & at(i, j)) == BOTHPOSSIBLE) {                            
                            decidable = false;
                            break;
                        }
                    if (decidable)
                        for (std::size_t j = 0; j < n; j++)
                            result[j] &= line[j];
                }
                else {
                    ptr_list[t] = (t == 0 ? line : ptr_list[t - 1] + 1);
                    for (int k = 0; k < row[t]; k++)
                        *ptr_list[t]++ = BLACK;
                    t++;
                    break;
                }
                while (--t >= 0)
            default:
                    if (s != 2 && ptr_list[t] < line + n) {
                        ptr_list[t][-row[t]] = WHITE;
                        *ptr_list[t]++ = BLACK;
                        combo = 0;
                        t++;
                        break;
                    }
                    else {
                        s = 2;
                        if (combo == 0)
                            break;
                        combo--;
                        for (int k = 0; k < row[t]; k++)
                            *--ptr_list[t] = WHITE;
                    }
            }
        if (result[0] == INDETERMINED) // no placement of the clue fits the cells known so far
            contradiction = true;
        for (std::size_t j = 0; j < n; j++)
            if ((result[j] == WHITE || result[j] == BLACK) && at(i, j) == INDETERMINED) {
                at(i, j) = result[j];
                has_changed = true;
            }
        delete[] line;
        delete[] result;
        delete[] ptr_list;
        for (std::size_t j = 0; j < n; j++)
            all_done &= (at(i, j) != INDETERMINED);
        if (all_done)
            row_dones[i] = true;
    }
    return has_changed;
}

bool Nonogram::Solver::traverseCol(const std::size_t j)
{
    bool has_changed = false, all_done = true;

    if (!col_dones[j]) {
        const Array<int> &col = cols[j];
        int combo = 0, s = 0, t = 0;
        Cell *const line = new Cell [m], *const result = new Cell [m], **const ptr_list = new Cell *[col.size()];

        for (std::size_t i = 0; i < m; i++) {
            line[i] = WHITE;
            result[i] = INDETERMINED; // ANDed with every placement that fits
        }
        for (std::size_t k = 0; k < col.size(); k++)
            ptr_list[k] = nullptr;
        for (s = 0; t >= 0; s /= 2)
            switch (s) {
            case 0:
                combo++;
                if (int2size_t(t) == col.size()) {
                    bool decidable = true;
                    for (std::size_t i = 0; i < m; i++)
                        if ((line[i] & at(i, j)) == BOTHPOSSIBLE) {
                            decidable = false;
                            break;
                        }
                    if (decidable)
                        for (std::size_t i = 0; i < m; i++)
                            result[i] &= line[i];
                }
                else {
                    ptr_list[t] = (t == 0 ? line : ptr_list[t - 1] + 1);
                    for (int k = 0; k < col[t]; k++)
                        *ptr_list[t]++ = BLACK;
                    t++;
                    break;
                }
                while (--t >= 0)
            default:
                    if (s != 2 && ptr_list[t] < line + m) {
                        ptr_list[t][-col[t]] = WHITE;
                        *ptr_list[t]++ = BLACK;
                        combo = 0;
                        t++;
                        break;
                    }
                    else {
                        s = 2;
                        if (combo == 0)
                            break;
                        combo--;
                        for (int k = 0; k < col[t]; k++)
                            *--ptr_list[t] = WHITE;
                    }
            }
        if (result[0] == INDETERMINED) // no placement of the clue fits the cells known so far
            contradiction = true;
        for (std::size_t i = 0; i < m; i++)
            if ((result[i] == WHITE || result[i] == BLACK) && at(i, j) == INDETERMINED) {
                at(i, j) = result[i];
                has_changed = true;
            }
        delete[] line;
        delete[] result;
        delete[] ptr_list;
        for (std::size_t i = 0; i < m; i++)
            all_done &= (at(i, j) != INDETERMINED);
        if (all_done)
            col_dones[j] = true;
    }
    return has_changed;
}

bool Nonogram::Solver::traverseRowFast(const std::size_t i)
{
    bool has_changed = false;

    if (!row_dones[i]) {
        has_changed = solveLineFast(rows[i], i * n, 1, n);
        if (isLineDone(i * n, 1, n))
            row_dones[i] = true;
    }
    return has_changed;
}

bool Nonogram::Solver::traverseColFast(const std::size_t j)
{
    bool has_changed = false;

    if (!col_dones[j]) {
        has_changed = solveLineFast(cols[j], j, n, m);
        if (isLineDone(j, n, m))
            col_dones[j] = true;
    }
    return has_changed;
}

bool Nonogram::Solver::isLineDone(const std::size_t first, const std::size_t step, const std::size_t len) const
{
    for (std::size_t x = 0; x < len; x++)
        if (board[first + x * step] == INDETERMINED)
            return false;
    return true;
}

// Fast mode. Decides the line board[first + x * step], 0 <= x < len, without
// enumerating the placements of its clue (blocks 0..k-1):
//   fwd[x][j] : cells [0, x) can hold exactly blocks 0..j-1,
//   bwd[x][j] : cells [x, len) can hold exactly blocks j..k-1,
// where a block that ends before the line does also takes the white cell after it.
// A cell can be black (white) iff some placement that fits the known cells makes it
// black (white), i.e. iff a fwd/bwd pair joins through it. That decides the same
// cells as traverseRow()/traverseCol(), in O(len * k) time instead of exponential.
// Only j in [lo[x], hi[x]] matter at cell x: [0, x) has room for at most hi[x] blocks,
// and [x, len) for blocks j..k-1 only from j = lo[x] on. fwd and bwd are false outside.
bool Nonogram::Solver::solveLineFast(const Array<int> &clue, const std::size_t first, const std::size_t step, const std::size_t len)
{
    const std::size_t k = clue.size(), w = k + 1;
    Array<std::size_t> &whites = line_whites;     // whites[x]: number of known WHITE cells in [0, x)
    Array<unsigned char> &fwd = line_fwd, &bwd = line_bwd;
    Array<int> &black_cover = line_black_cover; // difference array of the cells some fitting block covers
    Array<unsigned char> &white_ok = line_white_ok;
    Array<std::size_t> &lo = line_lo, &hi = line_hi;
    bool has_changed = false;

    // The buffers are members, so that the search, which solves lines very often, does
    // not allocate memory for each line.
    whites.assign(len + 1, 0);
    fwd.assign((len + 1) * w, 0);
    bwd.assign((len + 1) * w, 0);
    black_cover.assign(len + 1, 0);
    white_ok.assign(len, 0);
    lo.assign(len, 0);
    hi.assign(len, 0);
    auto cell = [&](const std::size_t x) -> Cell & { return board[first + x * step]; };
    auto end_of = [&](const std::size_t x, const std::size_t b) { return x + static_cast<std::size_t>(clue[b]); };
    auto fits = [&](const std::size_t x, const std::size_t b) { // block b on [x, end) and, if the line goes on, a white cell after it
        const std::size_t e = end_of(x, b);
        return e <= len && whites[e] == whites[x] && (e == len || cell(e) != BLACK);
    };
    auto next = [&](const std::size_t x, const std::size_t b) { // first cell after block b at x and its white cell
        const std::size_t e = end_of(x, b);
        return e == len ? len : e + 1;
    };

    for (std::size_t x = 0; x < len; x++)
        whites[x + 1] = whites[x] + (cell(x) == WHITE ? 1 : 0);

    std::size_t before = 0, after = 0, j_hi = 0, j_lo = 0; // cells that blocks 0..j_hi-1 and j_lo..k-1 need
    for (std::size_t b = 0; b < k; b++)
        after += static_cast<std::size_t>(clue[b]) + (b + 1 < k ? 1 : 0);
    for (std::size_t x = 0; x < len; x++) {
        while (j_hi < k && before + static_cast<std::size_t>(clue[j_hi]) + 1 <= x)
            before += static_cast<std::size_t>(clue[j_hi++]) + 1;
        while (j_lo < k && after > len - x)
            after -= static_cast<std::size_t>(clue[j_lo]) + (j_lo + 1 < k ? 1 : 0), j_lo++;
        hi[x] = j_hi;
        lo[x] = j_lo;
    }

    fwd[0] = 1;
    for (std::size_t x = 0; x < len; x++)
        for (std::size_t j = lo[x]; j <= hi[x]; j++)
            if (fwd[x * w + j]) {
                if (cell(x) != BLACK)
                    fwd[(x + 1) * w + j] = 1;
                if (j < k && fits(x, j))
                    fwd[next(x, j) * w + j + 1] = 1;
            }
    if (!fwd[len * w + k]) { // no placement of the clue fits the cells known so far
        contradiction = true;
        return false;
    }

    bwd[len * w + k] = 1;
    for (std::size_t x = len; x-- > 0; )
        for (std::size_t j = lo[x]; j <= hi[x]; j++)
            bwd[x * w + j] = (cell(x) != BLACK && bwd[(x + 1) * w + j]) || (j < k && fits(x, j) && bwd[next(x, j) * w + j + 1]);

    for (std::size_t x = 0; x < len; x++)
        for (std::size_t j = lo[x]; j <= hi[x]; j++)
            if (fwd[x * w + j]) {
                if (cell(x) != BLACK && bwd[(x + 1) * w + j])
                    white_ok[x] = 1;
                if (j < k && fits(x, j) && bwd[next(x, j) * w + j + 1]) {
                    const std::size_t e = end_of(x, j);
                    black_cover[x]++;
                    black_cover[e]--;
                    if (e < len)
                        white_ok[e] = 1; // the white cell after the block
                }
            }

    int covered = 0;
    for (std::size_t x = 0; x < len; x++) {
        const bool black_ok = (covered += black_cover[x]) > 0;
        if (cell(x) == INDETERMINED && black_ok != (white_ok[x] != 0)) {
            if (black_ok)
                cell(x) = BLACK;
            else
                cell(x) = WHITE;
            has_changed = true;
        }
    }
    return has_changed;
}
