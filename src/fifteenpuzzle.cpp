#include "scratch.hpp"

#include <climits>
#include <cstdint>
#include <deque>

// The board is 4x4; cell c = 4 * row + column. In the goal, cell c holds tile c + 1
// and the blank (0) sits in cell 15. A move slides a tile next to the blank into it.

namespace
{
    constexpr int SIDE = 4;
    constexpr int CELLS = SIDE * SIDE;

    // Additive pattern databases (Korf & Felner, 2002). The tiles are split into three
    // groups; for each group, a table gives the fewest moves of the group's own tiles
    // that bring them home when moves of the other tiles are free. Every move slides a
    // tile of exactly one group, so the three costs add up to a lower bound on the
    // number of moves left.
    constexpr int GROUPS = 3;
    constexpr int GROUP_SIZE = 5;
    const int GROUP_TILES[GROUPS][GROUP_SIZE] = {
        { 1, 2, 3, 5, 6 },
        { 4, 7, 8, 11, 12 },
        { 9, 10, 13, 14, 15 },
    };

    // A group's position packs the cell of its i-th tile into bits 4i..4i+3, which
    // makes a 20-bit table index. While a table is built, bits 20..23 hold the blank.
    typedef std::uint32_t Code;
    constexpr int BLANK_SHIFT = 4 * GROUP_SIZE;
    constexpr Code CELL_MASK = 15;
    constexpr unsigned char UNSEEN = 255;

    struct Neighbours {
        int count[CELLS];
        int cell[CELLS][4];
        Neighbours()
        {
            for (int c = 0; c < CELLS; c++) {
                count[c] = 0;
                if (c >= SIDE)
                    cell[c][count[c]++] = c - SIDE;
                if (c < CELLS - SIDE)
                    cell[c][count[c]++] = c + SIDE;
                if (c % SIDE != 0)
                    cell[c][count[c]++] = c - 1;
                if (c % SIDE != SIDE - 1)
                    cell[c][count[c]++] = c + 1;
            }
        }
    };

    const Neighbours NEIGHBOURS{ };

    int groupTileAt(const Code code, const int cell) // index of the group's tile in `cell`, or -1
    {
        for (int i = 0; i < GROUP_SIZE; i++)
            if (static_cast<int>((code >> (4 * i)) & CELL_MASK) == cell)
                return i;
        return -1;
    }

    // 0-1 breadth-first search over (cells of the group's tiles, cell of the blank),
    // starting from every goal position of the group: moving one of the group's tiles
    // costs 1, moving any other tile costs nothing. The table keeps, for each position
    // of the group, the cost minimized over the blank's cell.
    Array<unsigned char> buildPatternDatabase(const int (&group)[GROUP_SIZE])
    {
        Array<unsigned char> dist(std::size_t{ 1 } << (BLANK_SHIFT + 4), UNSEEN);
        Array<unsigned char> table(std::size_t{ 1 } << BLANK_SHIFT, UNSEEN);
        std::deque<Code> queue{ };
        Code goal = 0;

        for (int i = 0; i < GROUP_SIZE; i++)
            goal |= static_cast<Code>(group[i] - 1) << (4 * i);
        for (int b = 0; b < CELLS; b++)
            if (groupTileAt(goal, b) < 0) {
                const Code start = goal | (static_cast<Code>(b) << BLANK_SHIFT);
                dist[start] = 0;
                queue.push_back(start);
            }
        while (!queue.empty()) {
            const Code code = queue.front();
            const int cost = dist[code], blank = static_cast<int>(code >> BLANK_SHIFT);

            queue.pop_front();
            for (int k = 0; k < NEIGHBOURS.count[blank]; k++) {
                const int cell = NEIGHBOURS.cell[blank][k], i = groupTileAt(code, cell);
                Code next = (code & ~(CELL_MASK << BLANK_SHIFT)) | (static_cast<Code>(cell) << BLANK_SHIFT);
                int next_cost = cost;

                if (i >= 0) { // the group's tile in `cell` slides into the blank
                    next = (next & ~(CELL_MASK << (4 * i))) | (static_cast<Code>(blank) << (4 * i));
                    next_cost++;
                }
                if (next_cost < dist[next]) {
                    dist[next] = static_cast<unsigned char>(next_cost);
                    if (i >= 0)
                        queue.push_back(next);
                    else
                        queue.push_front(next);
                }
            }
        }
        for (std::size_t code = 0; code < dist.size(); code++) {
            unsigned char &entry = table[code & ((std::size_t{ 1 } << BLANK_SHIFT) - 1)];
            if (dist[code] < entry)
                entry = dist[code];
        }
        return table;
    }

    const Array<unsigned char> *patternDatabases(void) // built on first use, about a second
    {
        static const Array<unsigned char> tables[GROUPS] = {
            buildPatternDatabase(GROUP_TILES[0]),
            buildPatternDatabase(GROUP_TILES[1]),
            buildPatternDatabase(GROUP_TILES[2]),
        };
        return tables;
    }

    // IDA*: depth-first searches with a growing bound on f = g + h. h is the sum of the
    // three pattern database costs, taken for the board and for its mirror image across
    // the main diagonal, whichever is larger: renaming each tile after the mirror of its
    // home turns the mirror image into a puzzle with the same goal and the same distance
    // to it. h never overestimates and changes by at most 1 per move, so the first
    // solution found is a shortest one.
    class Search {
        const Array<unsigned char> *const tables;
        int board[CELLS];
        int blank;
        Code code[GROUPS];
        int group_of[CELLS];     // tile -> its group
        int shift_of[CELLS];     // tile -> bit offset of its cell in its group's code
        Code mirror[GROUPS];     // the codes of the mirror image
        int mirror_group[CELLS]; // tile -> group of the tile it becomes in the mirror image
        int mirror_shift[CELLS]; // tile -> bit offset of that tile
        Array<int> path;         // tiles slid so far
        static int transpose(const int cell) // cell (r, c) -> cell (c, r)
        {
            return SIDE * (cell % SIDE) + cell / SIDE;
        }
    public:
        Search(const Array<int> &tiles, const Array<unsigned char> *const tables)
            : tables{ tables }, blank{ 0 }, path{ }
        {
            for (int t = 0; t < CELLS; t++)
                group_of[t] = shift_of[t] = 0;
            for (int g = 0; g < GROUPS; g++) {
                code[g] = 0;
                for (int i = 0; i < GROUP_SIZE; i++) {
                    group_of[GROUP_TILES[g][i]] = g;
                    shift_of[GROUP_TILES[g][i]] = 4 * i;
                }
            }
            for (int t = 0; t < CELLS; t++) {
                const int image = t == 0 ? 0 : transpose(t - 1) + 1; // the tile whose home mirrors t's
                mirror_group[t] = group_of[image];
                mirror_shift[t] = shift_of[image];
            }
            for (int g = 0; g < GROUPS; g++)
                mirror[g] = 0;
            for (int c = 0; c < CELLS; c++) {
                const int tile = tiles[c];
                board[c] = tile;
                if (tile == 0)
                    blank = c;
                else {
                    code[group_of[tile]] |= static_cast<Code>(c) << shift_of[tile];
                    mirror[mirror_group[tile]] |= static_cast<Code>(transpose(c)) << mirror_shift[tile];
                }
            }
        }
        Array<int> run(void)
        {
            for (int bound = estimate(); ; ) {
                const int next = dfs(0, bound, -1);
                if (next < 0)
                    return path;
                bound = next;
            }
        }
    private:
        int estimate(void) const
        {
            const int direct = tables[0][code[0]] + tables[1][code[1]] + tables[2][code[2]];
            const int mirrored = tables[0][mirror[0]] + tables[1][mirror[1]] + tables[2][mirror[2]];

            return direct > mirrored ? direct : mirrored;
        }
        void slide(const int from) // the tile in `from` slides into the blank
        {
            const int tile = board[from], to = blank, g = group_of[tile], s = shift_of[tile];
            const int mg = mirror_group[tile], ms = mirror_shift[tile];

            board[to] = tile;
            board[from] = 0;
            blank = from;
            code[g] = code[g] - (static_cast<Code>(from) << s) + (static_cast<Code>(to) << s);
            mirror[mg] = mirror[mg] - (static_cast<Code>(transpose(from)) << ms) + (static_cast<Code>(transpose(to)) << ms);
        }
        int dfs(const int g, const int bound, const int previous_blank) // -1 when solved, else the next bound
        {
            const int h = estimate(), here = blank;
            int next = INT_MAX;

            if (g + h > bound)
                return g + h;
            if (h == 0) // every group is home, so the puzzle is solved
                return -1;
            for (int k = 0; k < NEIGHBOURS.count[here]; k++) {
                const int from = NEIGHBOURS.cell[here][k];
                if (from == previous_blank) // would undo the last move
                    continue;
                path.push_back(board[from]);
                slide(from);
                const int result = dfs(g + 1, bound, here);
                if (result < 0)
                    return result;
                slide(here);
                path.pop_back();
                if (result < next)
                    next = result;
            }
            return next;
        }
    };
}

void scratch::fifteenpuzzle()
{
    const String file_name = scratch::askFileName("Enter the file name of the 15-puzzle: ");

    try {
        const auto puzzle = FifteenPuzzle::scanPuzzle(file_name.c_str());

        std::cout << std::endl;
        std::cout << puzzle.show();
        std::cout << std::endl;
        if (!puzzle.isSolvable()) {
            std::cout << "the puzzle has no solution...\n";
            return;
        }
        std::cout << "Searching for a shortest solution...\n";
        std::cout.flush();
        const auto moves = puzzle.solve();
        if (moves.empty()) {
            std::cout << "The puzzle is already solved.\n";
            return;
        }
        std::cout << "Solved in " << moves.size() << " moves. Slide these tiles into the blank, in order:\n";
        for (std::size_t k = 0; k < moves.size(); k++)
            std::cout << moves[k] << ((k + 1) % 15 == 0 || k + 1 == moves.size() ? '\n' : ' ');
    }
    catch (const FifteenPuzzle::Exception &e) {
        std::cout << e.what();
        std::cout << "Abort...\n";
    }
    catch (const std::exception &) {
        std::cout << "Abort...\n";
    }
}

FifteenPuzzle::Exception::Exception(const char *const err_msg)
    : err_msg{ err_msg }
{
}

FifteenPuzzle::Exception::Exception(const String &err_msg)
    : err_msg{ err_msg }
{
}

FifteenPuzzle::FifteenPuzzle(const Array<int> &tiles)
    : tiles{ tiles }
{
}

namespace
{
    String puzzleError(const String &what)
    {
        return "***FifteenPuzzle::scanPuzzle(): " + what + "...\n";
    }

    String lineError(const int line, const String &what)
    {
        std::stringstream res{ };

        res << "line " << line << ": " << what;
        return puzzleError(res.str());
    }
}

FifteenPuzzle FifteenPuzzle::scanPuzzle(const char *const file_name)
{
    std::ifstream file{ };

    if (*file_name == '\0')
        throw Exception{ puzzleError("no file name") };
    file.open(file_name, std::ios::in);
    if (!file.is_open())
        throw Exception{ puzzleError("cannot open \"" + String{ file_name } + "\"") };
    return readPuzzle(file);
}

// The 16 numbers of the cells, row by row, separated by spaces or line ends; 0 is the
// blank. An example is in etc/fifteenpuzzle1.txt.
FifteenPuzzle FifteenPuzzle::readPuzzle(std::istream &in)
{
    Array<int> tiles = {}, line_of(CELLS, 0); // line_of[t]: the file line of tile t
    LineReader reader{ in };
    String line{ };

    if (reader.isUtf16())
        throw Exception{ puzzleError("the file is UTF-16 text; save it as ANSI or UTF-8") };
    while (reader.next(line)) {
        Array<int> nums{ };
        try {
            nums = IntegerHelper::scanIntegers(line);
        }
        catch (const std::invalid_argument &bad) {
            throw Exception{ lineError(reader.number(), "\"" + String{ bad.what() } + "\" is not a number") };
        }
        for (const int tile : nums) {
            std::stringstream what{ };
            if (tiles.size() == static_cast<std::size_t>(CELLS))
                throw Exception{ lineError(reader.number(), "more than 16 numbers") };
            if (tile < 0 || tile >= CELLS) {
                what << tile << " is not a tile (the tiles are 1 to 15, and 0 is the blank)";
                throw Exception{ lineError(reader.number(), what.str()) };
            }
            if (line_of[tile] > 0) {
                what << tile << " appears twice (also on line " << line_of[tile] << ")";
                throw Exception{ lineError(reader.number(), what.str()) };
            }
            line_of[tile] = reader.number();
            tiles.push_back(tile);
        }
    }
    if (tiles.size() < static_cast<std::size_t>(CELLS)) {
        std::stringstream what{ };
        what << "the file has " << tiles.size() << " numbers, but a 15-puzzle has 16 cells (0 is the blank)";
        throw Exception{ puzzleError(what.str()) };
    }
    return FifteenPuzzle{ tiles };
}

bool FifteenPuzzle::isWellFormed() const
{
    Array<bool> seen(CELLS, false);

    if (tiles.size() != static_cast<std::size_t>(CELLS))
        return false;
    for (const int tile : tiles) {
        if (tile < 0 || tile >= CELLS || seen[tile])
            return false;
        seen[tile] = true;
    }
    return true;
}

// A horizontal move changes neither the number of inversions among the tiles (read in
// row-major order, blank skipped) nor the blank's row. A vertical move changes the row
// by 1 and moves one tile past three others, changing the inversions by an odd amount.
// So the parity of (inversions + blank row) never changes. The goal has no inversions
// and the blank in row 3, and every arrangement with an odd sum is reachable, so that
// is exactly the solvable ones.
bool FifteenPuzzle::isSolvable() const
{
    int inversions = 0, blank_row = 0;

    if (!isWellFormed())
        return false;
    for (int c = 0; c < CELLS; c++) {
        if (tiles[c] == 0) {
            blank_row = c / SIDE;
            continue;
        }
        for (int d = c + 1; d < CELLS; d++)
            if (tiles[d] != 0 && tiles[d] < tiles[c])
                inversions++;
    }
    return (inversions + blank_row) % 2 == 1;
}

Array<int> FifteenPuzzle::solve() const
{
    if (!isSolvable())
        throw Exception{ "***FifteenPuzzle::solve(): the puzzle has no solution...\n" };
    Search search{ tiles, patternDatabases() };
    return search.run();
}

String FifteenPuzzle::show() const
{
    std::stringstream res{ };

    if (tiles.size() != static_cast<std::size_t>(CELLS))
        throw Exception{ "***FifteenPuzzle::show(): puzzle ill-formed...\n" };
    for (int r = 0; r < SIDE; r++) {
        for (int c = 0; c < SIDE; c++) {
            const int tile = tiles[r * SIDE + c];
            if (c > 0)
                res << ' ';
            if (tile == 0)
                res << " _";
            else
                res << (tile < 10 ? " " : "") << tile;
        }
        res << '\n';
    }
    return res.str();
}
