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
            total += static_cast<long long int>(block) + 1;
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
    long long int row_total = 0, col_total = 0; // a sum of a few ints need not fit in an int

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
            for (std::size_t k = 0; k < rows[i].size(); k++)
                if (rows[i][k] <= 0)
                    return false;
                else
                    row_total += rows[i][k];
            if (cellsNeeded(rows[i]) > static_cast<long long int>(n)) // a row has n cells
                return false;
        }
    for (std::size_t j = 0; j < n; j++)
        if (cols[j][0] == 0) {
            if (cols[j].size() != 1)
                return false;
        }
        else {
            for (std::size_t k = 0; k < cols[j].size(); k++)
                if (cols[j][k] <= 0)
                    return false;
                else
                    col_total += cols[j][k];
            if (cellsNeeded(cols[j]) > static_cast<long long int>(m)) // a column has m cells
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
      trail{ }, queue{ }, queued{ Array<bool>(m + n, false) }, guesses{ }, found{ }, open_cells{ 0 }, guess_count{ 0 },
      probed{ }, probe_cells{ }, agreed{ }, probes{ }, line_changed{ }, line_seen{ }, clock{ 1 }, seen_stamp{ 0 }, randomize{ false }, random_state{ 2463534242UL }, run_count{ 1 }, run_length{ 1 }, run_start{ 0 }, line_whites{ }, line_fwd{ }, line_bwd{ }, line_black_cover{ }, line_white_ok{ }, line_lo{ }, line_hi{ }
{
    // Cell{ INDETERMINED } passes a copy: binding the static member itself to
    // vector's const reference would need an out-of-line definition before C++17.
}

std::string Nonogram::Solver::solve()
{
    std::stringstream res{ };

    switch (run()) {
    case Verdict::none:
        return std::string{ "the puzzle has no solution...\n" };
    case Verdict::unknown:
        return std::string{ "cannot solve the puzzle by line logic alone (the fast mode searches further)...\n" };
    case Verdict::multiple:
        res << "The puzzle has more than one solution. Two of them:\n\n";
        res << show(found[0]) << '\n';
        res << show(found[1]) << '\n';
        return res.str();
    case Verdict::unique:
        res << show(found[0]) << '\n';
        if (mode == Mode::fast) {
            res << "This is the only solution.";
            if (open_cells > 0)
                res << " Line logic alone left " << open_cells << " cells open";
            if (guess_count > 0)
                res << "; the search made " << guess_count << " guesses";
            res << (open_cells > 0 ? ".\n" : "\n");
        }
        return res.str();
    }
    return std::string{ };
}

// A copy of the solver does the work, and this one only takes its results: so it can run
// again, with the same answer.
Nonogram::Solver::Verdict Nonogram::Solver::run()
{
    found.clear();
    open_cells = guess_count = 0;

    Solver work{ *this };
    const Verdict verdict = work.runOnce();

    found = work.found;
    open_cells = work.open_cells;
    guess_count = work.guess_count;
    return verdict;
}

// Line logic first: solve every row and column again and again until nothing changes.
// It only decides cells that every solution shares, so if it decides them all, that is
// the only solution. In fast mode, the cells it leaves open are then searched.
Nonogram::Solver::Verdict Nonogram::Solver::runOnce()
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
        return Verdict::none;

    for (std::size_t i = 0; i < m; i++)
        all_done &= row_dones[i];
    for (std::size_t j = 0; j < n; j++)
        all_done &= col_dones[j];

    if (all_done) {
        found.push_back(board);
        return Verdict::unique;
    }
    if (mode == Mode::classic)
        return Verdict::unknown;
    return search();
}

const Array<Array<Nonogram::Solver::Cell>> &Nonogram::Solver::solutions() const
{
    return found;
}

std::size_t Nonogram::Solver::guessCount() const
{
    return guess_count;
}

std::string Nonogram::Solver::show(const Array<Cell> &cells) const
{
    std::stringstream res{ };

    for (std::size_t i = 0; i < m; i++) {
        for (std::size_t j = 0; j < n; j++)
            switch (cells[i * n + j]) {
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
    return res.str();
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
            trail.push_back(first + x * step);
            has_changed = true;
        }
    }
    return has_changed;
}

// Fast mode, when line logic leaves cells open. A search tries each open cell both
// ways (probe()), which decides the cells that only one way leaves possible; then it
// guesses a cell and goes on from there. When no value is left for some cell, it undoes
// back to the last guess and tries the guess's other value instead. This visits every
// solution, so a search ends at the second solution it finds, or when it has tried
// everything: then the puzzle has exactly the solutions it found.
// A search can lose itself for a long time under an early guess that leads nowhere,
// and which guess does so depends on the puzzle. So if this search, which picks its
// guesses in a fixed way, has not finished after 1000 guesses, a second one joins in:
// a copy that breaks ties at random and, until it finds a solution, starts over after
// 50, 50, 100, 50, 50, 100, 200, ... guesses (restart(): mostly short runs, now and
// then a longer one). The two take turns, each making as many guesses in a turn as
// this one has made so far. The verdict comes from the one that finishes first, or
// from both if they find two different solutions between them; either way it takes at
// most about twice as long as the better of the two.
//   trail   : the cells decided so far, in order; undo() resets those after a mark
//   guesses : the guesses in force, innermost last, each with the trail size before it
Nonogram::Solver::Verdict Nonogram::Solver::search()
{
    Array<Array<Cell>> known{ }; // the different solutions the two searches found
    std::size_t budget = 1000;

    for (const Cell cell : board)
        if (cell == INDETERMINED)
            open_cells++;
    probed.assign(board.size(), Cell{ INDETERMINED }); // a copy, as in the constructor
    probes.assign(board.size(), Probe{ 0, 0, 0, Array<std::size_t>{ } });
    line_changed.assign(m + n, 1);
    line_seen.assign(m + n, 0);

    Solver other{ *this };
    other.randomize = true;
    for (;;) {
        bool over = searchFor(budget);
        if (!over)
            over = other.searchFor(budget);
        for (const Solver *const searcher : { static_cast<const Solver *>(this), static_cast<const Solver *>(&other) })
            for (const Array<Cell> &solution : searcher->found)
                if (known.size() < 2 && (known.empty() || known[0] != solution))
                    known.push_back(solution);
        if (over || known.size() == 2)
            break;
        budget = guess_count;
    }
    found = known;
    guess_count += other.guess_count;
    if (found.empty())
        return Verdict::none;
    return found.size() == 1 ? Verdict::unique : Verdict::multiple;
}

// Goes on with the search until it is over (true), or until it has made `budget` more
// guesses (false): then it stops where it was about to guess, and can go on later.
bool Nonogram::Solver::searchFor(const std::size_t budget)
{
    const std::size_t start = guess_count;

    for (;;) {
        std::size_t cell = board.size();
        Cell value = BLACK;
        bool consistent = probe(cell, value);

        if (consistent) {
            if (cell == board.size()) { // every cell decided, and every line fits its clue
                found.push_back(board);
                if (found.size() == 2)
                    return true;
                consistent = false;
            }
            else if (guess_count - start >= budget)
                return false;
            else if (randomize && found.empty() && guess_count - run_start >= RESTART_UNIT * run_length)
                restart();
            else {
                guesses.push_back(Guess{ trail.size(), cell, value, false });
                decide(cell, value);
                consistent = propagate();
                touch(guesses.back().mark);
            }
        }
        if (!consistent && !backtrack())
            return true;
    }
}

// Undoes every guess, back to where the search began, and sets the length of the next
// run. The lengths, in units of RESTART_UNIT guesses, are Luby's sequence 1, 1, 2, 1, 1,
// 2, 4, 1, 1, 2, ..., by Knuth's "reluctant doubling": with (u, v) from (1, 1), v is
// the next length; then (u + 1, 1) if v is the lowest set bit of u, else (u, 2v).
void Nonogram::Solver::restart()
{
    if (!guesses.empty()) {
        touch(guesses.front().mark);
        undo(guesses.front().mark);
        guesses.clear();
    }
    if ((run_count & (~run_count + 1)) == run_length) {
        run_count++;
        run_length = 1;
    }
    else
        run_length *= 2;
    run_start = guess_count;
}

// Tries each open cell black and white, solving lines after each try. If one value
// leads to a contradiction, the cell takes the other; if both tries decide some other
// cell alike, that cell takes that value. Goes round the cells until a whole round
// decides nothing. False if some cell can be neither black nor white.
// Sets `best` to the open cell to guess, or to board.size() if none is open: the one
// whose two tries decide the most cells (the largest product of the two counts), so
// that either guess gets far. `value` is the value whose try decides fewer cells: it
// leaves more freedom, so it is likelier to lead to a solution, and is tried first.
// In the search that breaks ties at random, each product is cut by up to half at
// random, and one value in ten is swapped, so that its runs differ.
// A try only reads the lines it solves, so its outcome stays the same until a cell of
// one of those lines changes: until then, probes[cell] keeps the counts of the two
// tries, and the cell is not tried again.
bool Nonogram::Solver::probe(std::size_t &best, Cell &value)
{
    const std::size_t cells = board.size();
    std::size_t cell = 0, quiet = 0; // quiet: cells passed since the last decision
    unsigned long long int best_score = 0;

    best = cells;
    while (quiet < cells) {
        quiet++;
        if (board[cell] == INDETERMINED && !isCurrent(probes[cell])) {
            const std::size_t mark = trail.size();
            Probe &result = probes[cell];
            bool black_ok = false, white_ok = false;

            seen_stamp++;
            result.lines.clear();
            assign(cell, BLACK);
            black_ok = propagate();
            result.black_count = trail.size() - mark;
            probe_cells.assign(trail.begin() + static_cast<std::ptrdiff_t>(mark), trail.end());
            for (const std::size_t x : probe_cells)
                probed[x] = board[x];
            noteLines(mark, result);
            undo(mark);

            assign(cell, WHITE);
            white_ok = propagate();
            result.white_count = trail.size() - mark;
            agreed.clear();
            if (black_ok && white_ok)
                for (std::size_t t = mark + 1; t < trail.size(); t++)
                    if (probed[trail[t]] == board[trail[t]])
                        agreed.push_back(2 * trail[t] + (board[trail[t]] == BLACK ? 1 : 0)); // the cell and its value
            noteLines(mark, result);
            undo(mark);
            for (const std::size_t x : probe_cells)
                probed[x] = INDETERMINED;

            if (!black_ok && !white_ok)
                return false;
            if (!black_ok || !white_ok || !agreed.empty()) {
                bool ok = false;
                if (!black_ok || !white_ok)
                    assign(cell, black_ok ? BLACK : WHITE);
                for (const std::size_t x : agreed)
                    assign(x / 2, x % 2 == 1 ? BLACK : WHITE);
                ok = propagate();
                touch(mark);
                if (!ok)
                    return false;
                result.at = 0;
                best = cells;
                best_score = 0;
                quiet = 0;
            }
            else
                result.at = clock;
        }
        if (board[cell] == INDETERMINED && probes[cell].at != 0) {
            const Probe &result = probes[cell];
            unsigned long long int score = static_cast<unsigned long long int>(result.black_count) * result.white_count;

            if (randomize)
                score = score * (100 - nextRandom() % 51);
            if (score > best_score) {
                best = cell;
                best_score = score;
                value = (result.black_count <= result.white_count ? BLACK : WHITE);
                if (randomize && nextRandom() % 10 == 0)
                    value = (value == BLACK ? WHITE : BLACK);
            }
        }
        cell = (cell + 1) % cells;
    }
    return true;
}

// Whether a try's result still holds: no cell of a line it solved has changed since.
bool Nonogram::Solver::isCurrent(const Probe &result) const
{
    if (result.at == 0)
        return false;
    for (const std::size_t line : result.lines)
        if (line_changed[line] > result.at)
            return false;
    return true;
}

// Adds to result.lines the row and the column of each cell in trail[mark..]: the lines
// the try solved.
void Nonogram::Solver::noteLines(const std::size_t mark, Probe &result)
{
    for (std::size_t t = mark; t < trail.size(); t++) {
        const std::size_t through[2] = { trail[t] / n, m + trail[t] % n };
        for (const std::size_t line : through)
            if (line_seen[line] != seen_stamp) {
                line_seen[line] = seen_stamp;
                result.lines.push_back(line);
            }
    }
}

// The cells trail[from..] were just decided, or are about to be undone: the tries
// that solved a line through one of them have to be made again.
void Nonogram::Solver::touch(const std::size_t from)
{
    clock++;
    for (std::size_t t = from; t < trail.size(); t++) {
        line_changed[trail[t] / n] = clock;
        line_changed[m + trail[t] % n] = clock;
    }
}

// Solves the queued lines, queueing the crossing line of each cell that changes, until
// the queue is empty. False if some line has no placement left.
bool Nonogram::Solver::propagate()
{
    for (std::size_t q = 0; q < queue.size() && !contradiction; q++) {
        const std::size_t line = queue[q], before = trail.size();

        queued[line] = false;
        if (line < m)
            solveLineFast(rows[line], line * n, 1, n);
        else
            solveLineFast(cols[line - m], line - m, n, m);
        for (std::size_t t = before; t < trail.size(); t++)
            enqueue(line < m ? m + trail[t] % n : trail[t] / n);
    }
    for (const std::size_t line : queue)
        queued[line] = false;
    queue.clear();
    return !contradiction;
}

// Goes back to the innermost guess that has a value left to try, and tries it. False
// when no guess has one: the search is over.
bool Nonogram::Solver::backtrack()
{
    while (!guesses.empty()) {
        Guess &guess = guesses.back();

        touch(guess.mark);
        undo(guess.mark);
        if (!guess.retried) {
            bool ok = false;
            guess.retried = true;
            guess.value = (guess.value == BLACK ? WHITE : BLACK);
            decide(guess.cell, guess.value);
            ok = propagate();
            touch(guess.mark);
            if (ok)
                return true;
        }
        else
            guesses.pop_back();
    }
    return false;
}

void Nonogram::Solver::decide(const std::size_t cell, const Cell value)
{
    guess_count++;
    assign(cell, value);
}

void Nonogram::Solver::assign(const std::size_t cell, const Cell value)
{
    board[cell] = value;
    trail.push_back(cell);
    enqueue(cell / n);
    enqueue(m + cell % n);
}

void Nonogram::Solver::undo(const std::size_t mark)
{
    while (trail.size() > mark) {
        board[trail.back()] = INDETERMINED;
        trail.pop_back();
    }
    contradiction = false;
}

unsigned long int Nonogram::Solver::nextRandom() // xorshift32: the same runs on every computer
{
    random_state ^= (random_state << 13) & 0xFFFFFFFFUL;
    random_state ^= random_state >> 17;
    random_state ^= (random_state << 5) & 0xFFFFFFFFUL;
    return random_state;
}

void Nonogram::Solver::enqueue(const std::size_t line)
{
    if (!queued[line]) {
        queued[line] = true;
        queue.push_back(line);
    }
}
