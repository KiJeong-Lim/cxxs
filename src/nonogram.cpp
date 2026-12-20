#include "scratch.hpp"

#define DEBUG 1

void scratch::solvenonogram(const Nonogram::Solver::Mode mode)
{
    std::string file_name{ };

    std::cout << "Enter the file name of the Nonogram puzzle: ";
    std::cout.flush();
    std::cin >> file_name;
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

Nonogram::Nonogram(const Array<Array<int>> &rows, const Array<Array<int>> &cols)
    : rows{ rows }, cols{ cols }
{
}

Nonogram Nonogram::scanPuzzle(const char *const file_name)
{
    Array<Array<int>> rows = {}, cols = {};
    std::ifstream file{ };
    std::string line{ };

    file.open(file_name, std::ios::in);
    if (!file.is_open())
        throw Exception{ "***Nonogram::scanPuzzle(): cannot open the file...\n" };
    while (std::getline(file, line)) {
        if (line == std::string{ "rows" })
            break;
    }
    while (std::getline(file, line)) {
        if (line == std::string{ "cols" })
            break;
        rows.push_back(IntegerHelper::scanIntegers(line));
    }
    while (std::getline(file, line)) {
        if (line == std::string{ "end" })
            break;
        cols.push_back(IntegerHelper::scanIntegers(line));
    }
    file.close();
    return Nonogram{ rows, cols };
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
    : m{ rows.size() }, n{ cols.size() }, rows{ rows }, cols{ cols }, row_dones{ Array<bool>(m, false) }, col_dones{ Array<bool>(n, false) }, board{ Array<Cell>(m * n, Cell{ INDETERMINED }) }, contradiction{ false }, mode{ mode }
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
bool Nonogram::Solver::solveLineFast(const Array<int> &clue, const std::size_t first, const std::size_t step, const std::size_t len)
{
    const std::size_t k = clue.size(), w = k + 1;
    Array<std::size_t> whites(len + 1, 0); // whites[x]: number of known WHITE cells in [0, x)
    Array<unsigned char> fwd((len + 1) * w, 0), bwd((len + 1) * w, 0);
    Array<int> black_cover(len + 1, 0);    // difference array of the cells some fitting block covers
    Array<bool> white_ok(len, false);
    bool has_changed = false;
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

    fwd[0] = 1;
    for (std::size_t x = 0; x < len; x++)
        for (std::size_t j = 0; j <= k; j++)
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
        for (std::size_t j = 0; j <= k; j++)
            bwd[x * w + j] = (cell(x) != BLACK && bwd[(x + 1) * w + j]) || (j < k && fits(x, j) && bwd[next(x, j) * w + j + 1]);

    for (std::size_t x = 0; x < len; x++)
        for (std::size_t j = 0; j <= k; j++)
            if (fwd[x * w + j]) {
                if (cell(x) != BLACK && bwd[(x + 1) * w + j])
                    white_ok[x] = true;
                if (j < k && fits(x, j) && bwd[next(x, j) * w + j + 1]) {
                    const std::size_t e = end_of(x, j);
                    black_cover[x]++;
                    black_cover[e]--;
                    if (e < len)
                        white_ok[e] = true; // the white cell after the block
                }
            }

    int covered = 0;
    for (std::size_t x = 0; x < len; x++) {
        const bool black_ok = (covered += black_cover[x]) > 0;
        if (cell(x) == INDETERMINED && black_ok != white_ok[x]) {
            if (black_ok)
                cell(x) = BLACK;
            else
                cell(x) = WHITE;
            has_changed = true;
        }
    }
    return has_changed;
}
