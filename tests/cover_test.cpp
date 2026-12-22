// Host tests of the exact cover engine and the pentomino solver. Run with `make test`.
//   - src/exactcover.hpp: an example of Knuth's, problems without items or options, options
//     that are refused, stopping early, the n queens, and random small problems against a
//     search over every set of options;
//   - the same problems before and after a search in which visit throws, solves, copies or
//     extends the problem, or an allocation fails, and a solution of very many options;
//   - the same engine as a second sudoku solver, against Sudoku::solve();
//   - pentomino files: what the parser accepts and the message, with its line, for each
//     mistake;
//   - published numbers of solutions for well-known boards;
//   - random small boards, many of them symmetric or with letters given, against a plain
//     search that grows the pieces cell by cell.

#include "exactcover.hpp"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <map>
#include <new>
#include <random>
#include <set>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#define HAS_STACK_LIMIT
#endif

extern long int allocations_left; // in fake_new.cpp: before the one that fails; negative: none does

namespace
{
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const String &what)
    {
        checks++;
        if (!ok) {
            failures++;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    void checkEqual(const String &got, const String &expected, const String &what)
    {
        check(got == expected, what + "\n  expected: " + expected + "\n  got:      " + got);
    }

    // ---- The exact cover engine ----

    typedef std::set<Array<int>> Solutions; // each with its options in order

    // Every solution; `repeated` if the engine reports one of them twice.
    Solutions solutionsOf(ExactCover &problem, bool &repeated)
    {
        Solutions res{ };

        repeated = false;
        problem.solve([&](const Array<int> &options) {
            Array<int> solution = options;
            std::sort(solution.begin(), solution.end());
            repeated = !res.insert(solution).second || repeated;
            return true;
        });
        return res;
    }

    String refusal(ExactCover &problem, const Array<int> &option)
    {
        try {
            problem.addOption(option);
            return "(no error)";
        }
        catch (const std::invalid_argument &e) {
            return e.what();
        }
    }

    std::size_t queens(const int n) // ways to put n queens on an n x n board, none attacking another
    {
        // A queen in each row and in each column, and at most one on each diagonal.
        ExactCover problem{ 2 * n, 2 * (2 * n - 1) };
        std::size_t count = 0;

        for (int r = 0; r < n; r++)
            for (int c = 0; c < n; c++)
                problem.addOption({ r, n + c, 2 * n + r + c, 4 * n - 1 + n - 1 + r - c });
        problem.solve([&](const Array<int> &) {
            count++;
            return true;
        });
        return count;
    }

    void testExactCover()
    {
        bool repeated = false;

        // The first example in Knuth's section: items a to g, and one solution.
        ExactCover example{ 7 };
        for (const Array<int> &option : Array<Array<int>>{ { 2, 4 }, { 0, 3, 6 }, { 1, 2, 5 }, { 0, 3, 5 }, { 1, 6 }, { 3, 4, 6 } })
            example.addOption(option);
        check(solutionsOf(example, repeated) == Solutions{ { 0, 3, 4 } } && !repeated, "Knuth's example");
        check(solutionsOf(example, repeated) == Solutions{ { 0, 3, 4 } } && example.optionCount() == 6, "solve() leaves the problem as it was");
        check(example.addOption({ 0, 1, 3, 5, 6 }) == 6, "options are numbered from 0");
        check(solutionsOf(example, repeated) == Solutions{ { 0, 3, 4 }, { 0, 6 } }, "an option added after a search");

        // The example in exactcover.hpp.
        ExactCover secondary{ 4, 1 };
        secondary.addOption({ 0, 1, 4 });
        secondary.addOption({ 2, 3, 4 });
        secondary.addOption({ 2, 3 });
        check(solutionsOf(secondary, repeated) == Solutions{ { 0, 2 } }, "a secondary item is covered at most once");

        ExactCover nothing{ 0, 2 };
        nothing.addOption({ 0, 1 });
        check(solutionsOf(nothing, repeated) == Solutions{ { } } && nothing.choices() == 0, "nothing to cover: one solution, without options");
        ExactCover impossible{ 2 };
        impossible.addOption({ 0 });
        check(solutionsOf(impossible, repeated).empty(), "an item without options: no solution");

        ExactCover strict{ 2, 1 };
        checkEqual(refusal(strict, { }), "ExactCover: an option without items", "an empty option");
        checkEqual(refusal(strict, { 0, 1, 0 }), "ExactCover: an option with the same item twice", "an item twice in an option");
        checkEqual(refusal(strict, { 0, 3 }), "ExactCover: an option with an item that does not exist", "an item that does not exist");
        checkEqual(refusal(strict, { -1 }), "ExactCover: an option with an item that does not exist", "a negative item");
        checkEqual(refusal(strict, { INT_MAX }), "ExactCover: an option with an item that does not exist", "the largest int as an item");
        strict.addOption({ 0, 1 });
        strict.addOption({ 1, 0, 2 });
        check(solutionsOf(strict, repeated) == Solutions{ { 0 }, { 1 } }, "a refused option leaves no trace");

        String too_many = "(no error)";
        try {
            ExactCover{ INT_MAX, INT_MAX };
        }
        catch (const std::length_error &e) {
            too_many = e.what();
        }
        checkEqual(too_many, "ExactCover: too many items", "more items than an int can count");

        // Stopping at the k-th solution must leave the problem fit for another search.
        for (int stop = 1; stop <= 3; stop++) {
            ExactCover problem{ 1 };
            int seen = 0;
            for (int k = 0; k < 3; k++)
                problem.addOption({ 0 });
            problem.solve([&](const Array<int> &) { return ++seen < stop; });
            check(seen == stop && solutionsOf(problem, repeated).size() == 3, "stopping at a solution");
        }

        const std::size_t QUEENS[] = { 1, 0, 0, 2, 10, 4, 40, 92, 352 };
        for (int n = 1; n <= 9; n++)
            check(queens(n) == QUEENS[n - 1], "the queens on a board of side " + IntegerHelper::showIntegers({ n }));
    }

    Array<Array<int>> inOrder(ExactCover &problem) // the solutions, in the order they are found
    {
        Array<Array<int>> res{ };

        problem.solve([&](const Array<int> &options) {
            res.push_back(options);
            return true;
        });
        return res;
    }

    // visit may throw or use the problem it is given a solution of, and an allocation may
    // fail. Whatever happens in a search, the problem must be as it was before.
    void testExactCoverStaysIntact()
    {
        // The smallest case: one item, one option.
        ExactCover smallest{ 1 };
        String caught{ };
        smallest.addOption({ 0 });
        try {
            smallest.solve([](const Array<int> &) -> bool { throw std::runtime_error{ "from visit" }; });
        }
        catch (const std::runtime_error &e) {
            caught = e.what();
        }
        checkEqual(caught, "from visit", "an exception gets out of solve()");
        check(inOrder(smallest) == Array<Array<int>>{ { 0 } }, "and the next search finds the solution, not an empty one");

        std::mt19937 rng{ 20261222u };
        int tried = 0, thrown = 0, nested = 0, copied = 0, grown = 0, failed = 0, failed_options = 0;
        bool ok = true;

        while (tried < 300) {
            const int primary = 1 + static_cast<int>(rng() % 6), secondary = static_cast<int>(rng() % 3);
            ExactCover problem{ primary, secondary }, larger{ primary, secondary };
            Array<int> extra{ };

            for (int k = 4 + static_cast<int>(rng() % 12); k > 0; k--) {
                Array<int> option{ };
                for (int i = 0; i < primary + secondary; i++)
                    if (rng() % 3 == 0)
                        option.push_back(i);
                if (option.empty())
                    continue;
                larger.addOption(option);
                if (k > 1)
                    problem.addOption(option);
                else
                    extra = option;
            }

            const Array<Array<int>> solutions = inOrder(problem);
            const std::size_t choices = problem.choices(), size = solutions.size();
            const auto intact = [&](ExactCover &p) { return inOrder(p) == solutions && p.choices() == choices; };

            if (solutions.empty() || extra.empty())
                continue;
            tried++;
            for (std::size_t stop = 1; stop <= std::min<std::size_t>(size, 4); stop++) { // at the first visits, one after another
                std::size_t seen = 0, so_far = 0;
                problem.solve([&](const Array<int> &) {
                    so_far = problem.choices();
                    return ++seen < stop;
                });
                ok = ok && seen == stop && problem.choices() == so_far && intact(problem);
                for (const bool throws : { false, true }) { // the same, but visit solves the problem before it ends the search
                    seen = 0;
                    try {
                        problem.solve([&](const Array<int> &) -> bool {
                            if (++seen < stop)
                                return true;
                            ok = ok && intact(problem);
                            if (throws)
                                throw std::runtime_error{ "from visit" };
                            return false;
                        });
                        ok = ok && !throws;
                    }
                    catch (const std::runtime_error &) {
                        ok = ok && throws;
                        thrown++;
                    }
                    ok = ok && seen == stop && problem.choices() == so_far && intact(problem);
                }
            }

            Array<ExactCover> copies{ };
            Array<Array<int>> seen{ };
            problem.solve([&](const Array<int> &options) { // solves the problem again, and copies it
                nested++;
                ok = ok && intact(problem);
                copies.push_back(problem);
                seen.push_back(options);
                return true;
            });
            ok = ok && seen == solutions && problem.choices() == choices && intact(problem);
            for (ExactCover &copy : copies) {
                copied++;
                ok = ok && intact(copy);
            }

            ExactCover growing = problem;
            seen.clear();
            growing.solve([&](const Array<int> &options) { // gives it one more option, for the next search
                if (seen.empty())
                    growing.addOption(extra);
                seen.push_back(options);
                return true;
            });
            grown++;
            ok = ok && seen == solutions && inOrder(growing) == inOrder(larger) && growing.choices() == larger.choices();

            for (long int step = 0; ; step++) { // each allocation of a search in turn
                bool threw = false;
                allocations_left = step;
                try {
                    problem.solve([](const Array<int> &) { return true; });
                }
                catch (const std::bad_alloc &) {
                    threw = true;
                }
                allocations_left = -1;
                if (!threw)
                    break;
                failed++;
                ok = ok && problem.choices() <= choices && intact(problem);
            }
        }
        for (int count = 0; count < 100; count++) { // addOption(), with more and more room left in its arrays
            const Array<int> option{ 2, 0, 1 };
            ExactCover problem{ 3 };
            for (int k = 0; k < count; k++)
                problem.addOption({ k % 3 });
            const Array<Array<int>> solutions = inOrder(problem);
            bool threw = false;
            allocations_left = 0;
            try {
                problem.addOption(option);
            }
            catch (const std::bad_alloc &) {
                threw = true;
            }
            allocations_left = -1;
            if (threw) {
                failed_options++;
                ok = ok && problem.optionCount() == count && inOrder(problem) == solutions;
            }
        }
        std::printf("exact cover: %d problems intact after %d exceptions, %d searches inside a visit, %d copies and %d options made in one, and %d failed allocations\n",
                    tried, thrown, nested, copied, grown, failed + failed_options);
        check(ok, "no search changes the problem, however it ends");
        check(thrown > 300 && nested > 300 && failed > 300 && failed_options > 5, "there are enough of each");
    }

    // The search must not use the stack for each option of a solution: here there are
    // 20000, and the stack may not grow past 1 MB.
    void testDeepSolution()
    {
        ExactCover problem{ 20000 };
        std::size_t size = 0;

        for (int i = 0; i < 20000; i++)
            problem.addOption({ i });
#ifdef HAS_STACK_LIMIT
        struct rlimit usual, small;
        const bool limited = (getrlimit(RLIMIT_STACK, &usual) == 0);
        small = usual;
        small.rlim_cur = 1024 * 1024;
        if (limited)
            setrlimit(RLIMIT_STACK, &small);
#endif
        problem.solve([&](const Array<int> &options) {
            size = options.size();
            return true;
        });
#ifdef HAS_STACK_LIMIT
        if (limited)
            setrlimit(RLIMIT_STACK, &usual);
#endif
        check(size == 20000, "a solution of 20000 options");
    }

    void testExactCoverAgainstBruteForce()
    {
        std::mt19937 rng{ 20261222u };
        int tried = 0, agreed = 0, solvable = 0;
        std::size_t most = 0;

        for (int t = 0; t < 3000; t++) {
            const int primary = static_cast<int>(rng() % 7), secondary = static_cast<int>(rng() % 4);
            const int count = primary + secondary;
            ExactCover problem{ primary, secondary };
            Array<unsigned> options{ }; // as sets of items
            Solutions expected{ };
            bool repeated = false;

            for (int k = static_cast<int>(rng() % 13); k > 0 && count > 0; k--) {
                Array<int> items{ };
                unsigned mask = 0;
                for (int i = 0; i < count; i++)
                    if (rng() % 5 < 2) {
                        items.push_back(i);
                        mask |= 1u << i;
                    }
                if (items.empty())
                    continue;
                std::shuffle(items.begin(), items.end(), rng);
                problem.addOption(items);
                options.push_back(mask);
            }
            for (unsigned chosen = 0; chosen < 1u << options.size(); chosen++) {
                Array<int> solution{ };
                unsigned covered = 0;
                bool ok = true;
                for (std::size_t o = 0; o < options.size() && ok; o++)
                    if (chosen >> o & 1u) { // an option without a primary item takes no part
                        ok = (covered & options[o]) == 0 && (options[o] & ((1u << primary) - 1)) != 0;
                        covered |= options[o];
                        solution.push_back(static_cast<int>(o));
                    }
                if (ok && (covered & ((1u << primary) - 1)) == (1u << primary) - 1)
                    expected.insert(solution);
            }

            const bool ok = (solutionsOf(problem, repeated) == expected && !repeated);
            tried++;
            agreed += ok ? 1 : 0;
            solvable += expected.empty() ? 0 : 1;
            most = std::max(most, expected.size());
        }
        std::printf("exact cover: %d random problems (%d with a solution, up to %d solutions), %d agree\n", tried, solvable, static_cast<int>(most), agreed);
        check(tried == agreed, "every random exact cover problem agrees with the search over all sets of options");
    }

    // Sudoku as an exact cover: digit d in row r and column c covers the cell, d in the
    // row, d in the column and d in the box. At most two solutions.
    Array<Array<int>> coverSudoku(const Array<int> &clues)
    {
        ExactCover problem{ 4 * 81 };
        Array<Array<int>> found{ };
        Array<int> cell_of{ }, digit_of{ };

        for (int c = 0; c < 81; c++)
            for (int d = 1; d <= 9; d++)
                if (clues[c] == 0 || clues[c] == d) {
                    const int row = c / 9, column = c % 9, box = 3 * (row / 3) + column / 3;
                    problem.addOption({ c, 81 + 9 * row + d - 1, 162 + 9 * column + d - 1, 243 + 9 * box + d - 1 });
                    cell_of.push_back(c);
                    digit_of.push_back(d);
                }
        problem.solve([&](const Array<int> &options) {
            Array<int> grid(81, 0);
            for (const int o : options)
                grid[cell_of[o]] = digit_of[o];
            found.push_back(grid);
            return found.size() < 2;
        });
        return found;
    }

    void testSudokuAsExactCover()
    {
        std::mt19937 rng{ 20261222u };
        int tried = 0, agreed = 0, mix[3] = { 0, 0, 0 };

        for (int t = 0; t < 400; t++) {
            Array<int> grid(81, 0), digit{ 1, 2, 3, 4, 5, 6, 7, 8, 9 }, line[2], order{ };

            // A full grid: a pattern with its digits, rows and columns in another order.
            std::shuffle(digit.begin(), digit.end(), rng);
            for (Array<int> &lines : line) {
                Array<int> bands{ 0, 1, 2 };
                std::shuffle(bands.begin(), bands.end(), rng);
                for (const int band : bands) {
                    Array<int> inside{ 0, 1, 2 };
                    std::shuffle(inside.begin(), inside.end(), rng);
                    for (const int k : inside)
                        lines.push_back(3 * band + k);
                }
            }
            for (int c = 0; c < 81; c++) {
                const int row = line[0][c / 9], column = line[1][c % 9];
                grid[c] = digit[(3 * (row % 3) + row / 3 + column) % 9];
                order.push_back(c);
            }
            std::shuffle(order.begin(), order.end(), rng);
            for (int k = 24 + static_cast<int>(rng() % 20); k < 81; k++)
                grid[order[k]] = 0;
            if (t % 3 == 0) { // another digit in one cell: often no solution then
                const int cell = order[0], old = grid[cell];
                grid[cell] = 1 + static_cast<int>(rng() % 9);
                if (!Sudoku{ grid }.isWellFormed())
                    grid[cell] = old;
            }

            const Sudoku::Result result = Sudoku{ grid }.solve();
            const Array<Array<int>> found = coverSudoku(grid);
            bool ok = (found.size() == result.solutions.size());
            if (ok && found.size() == 1)
                ok = (found[0] == result.solutions[0]);
            for (const Array<int> &solution : found) // a solution of the exact cover is a full grid without clashes
                ok = ok && Sudoku{ solution }.isWellFormed() && std::count(solution.begin(), solution.end(), 0) == 0;
            tried++;
            agreed += ok ? 1 : 0;
            mix[found.size()]++;
        }
        std::printf("sudoku as exact cover: %d random puzzles (%d with one solution, %d with more, %d with none), %d agree with Sudoku::solve()\n",
                    tried, mix[1], mix[2], mix[0], agreed);
        check(tried == agreed, "the exact cover engine and Sudoku::solve() agree");
    }

    // ---- Pentomino files ----

    Pentomino read(const String &text)
    {
        std::stringstream in{ text };
        return Pentomino::readPuzzle(in);
    }

    String fileError(const String &text)
    {
        try {
            read(text);
            return "(no error)";
        }
        catch (const Pentomino::Exception &e) {
            return e.what();
        }
    }

    void testFiles()
    {
        const String err = "***Pentomino::scanPuzzle(): ";
        const String shown = ". . . .\n. * X .\n. . . *\n";

        checkEqual(read("....\n.*X.\n...*\n").show(), shown, "a board");
        checkEqual(read(shown).show(), shown, "readPuzzle() reads what show() writes");
        checkEqual(read("\xEF\xBB\xBF# a comment\r\n\r\n ....\r\n#...*\r\n.* X\t.  \r\n\r\n...*").show(), shown,
                   "a byte order mark, comments, blank lines, spaces, tabs, Windows line ends, no line end after the last row");
        checkEqual(fileError("....\n.x..\n..\n"), err + "line 2: \"x\" is not . (a cell to fill), * (a hole) or one of the pieces FILNPTUVWXYZ...\n", "a letter that is not a piece");
        checkEqual(fileError(".....\n..\xE2\x80\xA6..\n"), err + "line 2: a character that is not . (a cell to fill), * (a hole) or one of the pieces FILNPTUVWXYZ...\n", "a character that is not ASCII");
        checkEqual(fileError("# a comment\n.....\n\n....\n"), err + "line 4: a row of 4, but the first row, on line 2, has 5...\n", "a row too short");
        checkEqual(fileError("...\n...\n"), err + "the board has 6 cells to fill, but pentominoes cover 5 each...\n", "6 cells");
        checkEqual(fileError(String(65, '.')), err + "the board has 65 cells to fill, but the 12 pentominoes cover only 60...\n", "65 cells");
        checkEqual(fileError(""), err + "the file has no cells to fill...\n", "an empty file");
        checkEqual(fileError("***\n***\n"), err + "the file has no cells to fill...\n", "nothing but holes");
        checkEqual(fileError(String{ "\xFF\xFE.\0.\0", 6 }), err + "the file is UTF-16 text; save it as ANSI or UTF-8...\n", "a UTF-16 file");
        try {
            Pentomino::scanPuzzle("build/no such file.txt");
            check(false, "a missing file must not open");
        }
        catch (const Pentomino::Exception &e) {
            checkEqual(e.what(), err + "cannot open \"build/no such file.txt\"...\n", "a missing file");
        }
        for (const Array<String> &rows : Array<Array<String>>{ { }, { "...." }, { "...", ".." }, { ".....", "....?" }, { String(65, '.') } })
            try {
                Pentomino{ rows }.solve();
                check(false, "an ill-formed board must not be solved");
            }
            catch (const Pentomino::Exception &e) {
                checkEqual(e.what(), "***Pentomino::solve(): puzzle ill-formed...\n", "an ill-formed board");
            }
    }

    // ---- The reference for pentominoes ----

    typedef std::pair<int, int> Cell;
    typedef Array<Cell> Cells;

    // The same cells in the position, of the 8 that turning and turning over give, that
    // sorts first: two sets of cells are the same piece if this is equal.
    Cells standard(const Cells &cells)
    {
        Cells best{ };

        for (int t = 0; t < 8; t++) {
            Cells turned{ };
            for (const Cell &cell : cells) {
                int r = cell.first, c = cell.second;
                for (int k = 0; k < t % 4; k++) { // quarter turns
                    const int old = r;
                    r = c;
                    c = -old;
                }
                turned.push_back(Cell{ r, t < 4 ? c : -c });
            }
            int top = turned[0].first, left = turned[0].second;
            for (const Cell &cell : turned) {
                top = std::min(top, cell.first);
                left = std::min(left, cell.second);
            }
            for (Cell &cell : turned)
                cell = Cell{ cell.first - top, cell.second - left };
            std::sort(turned.begin(), turned.end());
            if (best.empty() || turned < best)
                best = turned;
        }
        return best;
    }

    // The pieces by their standard position, drawn here on their own, most of them turned
    // or turned over compared with src/pentomino.cpp.
    const std::map<Cells, char> &pieces()
    {
        static std::map<Cells, char> res{ };

        if (res.empty()) {
            const std::map<char, Array<String>> drawings{
                { 'F', { "##.", ".##", ".#." } }, { 'I', { "#", "#", "#", "#", "#" } }, { 'L', { "####", "#..." } },
                { 'N', { "###.", "..##" } }, { 'P', { "###", ".##" } }, { 'T', { "#..", "###", "#.." } },
                { 'U', { "##", "#.", "##" } }, { 'V', { "###", "#..", "#.." } }, { 'W', { ".##", "##.", "#.." } },
                { 'X', { ".#.", "###", ".#." } }, { 'Y', { "####", ".#.." } }, { 'Z', { ".##", ".#.", "##." } },
            };
            for (const auto &drawing : drawings) {
                Cells cells{ };
                for (std::size_t r = 0; r < drawing.second.size(); r++)
                    for (std::size_t c = 0; c < drawing.second[r].size(); c++)
                        if (drawing.second[r][c] == '#')
                            cells.push_back(Cell{ static_cast<int>(r), static_cast<int>(c) });
                res[standard(cells)] = drawing.first;
            }
        }
        return res;
    }

    typedef std::uint64_t Bits; // a set of cells, by their number among the cells to fill

    struct PlainPlace {
        Bits cells;
        char letter;
    };

    // Fills the first cell left with each piece not used yet that fits there.
    void fillPlain(const Array<Array<PlainPlace>> &places, const Bits left, const String &used, String &letters, Array<String> &found)
    {
        int first = 0;

        if (left == 0) {
            found.push_back(letters);
            return;
        }
        while (!(left >> first & 1u))
            first++;
        for (const PlainPlace &place : places[first])
            if ((place.cells & ~left) == 0 && used.find(place.letter) == String::npos) {
                for (std::size_t i = 0; i < letters.size(); i++)
                    if (place.cells >> i & 1u)
                        letters[i] = place.letter;
                fillPlain(places, left & ~place.cells, used + place.letter, letters, found);
            }
    }

    // Every solution, as rows of letters. The places of the pieces come from growing sets
    // of connected cells from each cell, one cell at a time.
    Array<Array<String>> solvePlain(const Array<String> &rows)
    {
        Cells cells{ };
        std::map<Cell, int> number{ };
        Array<Array<String>> res{ };

        for (std::size_t r = 0; r < rows.size(); r++)
            for (std::size_t c = 0; c < rows[r].size(); c++)
                if (rows[r][c] != '*') {
                    number[Cell{ static_cast<int>(r), static_cast<int>(c) }] = static_cast<int>(cells.size());
                    cells.push_back(Cell{ static_cast<int>(r), static_cast<int>(c) });
                }

        Array<Array<PlainPlace>> places(cells.size());
        for (std::size_t from = 0; from < cells.size(); from++) {
            std::set<Array<int>> sets{ { static_cast<int>(from) } };
            for (int size = 1; size < 5; size++) {
                std::set<Array<int>> larger{ };
                for (const Array<int> &set : sets)
                    for (const int i : set)
                        for (const Cell &step : Cells{ { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 } }) {
                            const auto next = number.find(Cell{ cells[i].first + step.first, cells[i].second + step.second });
                            if (next == number.end() || next->second < static_cast<int>(from) || std::count(set.begin(), set.end(), next->second) > 0)
                                continue;
                            Array<int> grown = set;
                            grown.push_back(next->second);
                            std::sort(grown.begin(), grown.end());
                            larger.insert(grown);
                        }
                sets = larger;
            }
            for (const Array<int> &set : sets) {
                Cells shape{ };
                Bits bits = 0;
                bool ok = true;
                for (const int i : set) {
                    shape.push_back(cells[i]);
                    bits |= Bits{ 1 } << i;
                }
                const char letter = pieces().at(standard(shape));
                for (const int i : set) {
                    const char given = rows[cells[i].first][cells[i].second];
                    ok = ok && (given == '.' || given == letter);
                }
                if (ok)
                    places[from].push_back(PlainPlace{ bits, letter });
            }
        }

        String letters(cells.size(), '.');
        Array<String> found{ };
        fillPlain(places, cells.size() == 64 ? ~Bits{ 0 } : (Bits{ 1 } << cells.size()) - 1, "", letters, found);
        for (const String &solution : found) {
            res.push_back(rows);
            for (std::size_t i = 0; i < cells.size(); i++)
                res.back()[cells[i].first][cells[i].second] = solution[i];
        }
        return res;
    }

    Array<String> quarterTurn(const Array<String> &rows)
    {
        Array<String> res(rows[0].size(), String(rows.size(), ' '));

        for (std::size_t r = 0; r < rows.size(); r++)
            for (std::size_t c = 0; c < rows[r].size(); c++)
                res[c][rows.size() - 1 - r] = rows[r][c];
        return res;
    }

    // The 8 pictures that turning and turning over give, the first being `rows` itself.
    Array<Array<String>> pictures(const Array<String> &rows)
    {
        Array<Array<String>> res{ rows };

        while (res.size() < 8) {
            res.push_back(quarterTurn(res.back()));
            if (res.size() == 4) {
                res.push_back(rows);
                for (String &row : res.back())
                    std::reverse(row.begin(), row.end());
            }
        }
        return res;
    }

    Array<String> crop(Array<String> rows) // without the rows and columns at the edges that are all holes
    {
        for (int side = 0; side < 4; side++) {
            while (rows[0].find_first_not_of('*') == String::npos)
                rows.erase(rows.begin());
            rows = quarterTurn(rows);
        }
        return rows;
    }

    // The filled board keeps the holes and the letters given, and each letter in it is that piece, once.
    bool fills(const Array<String> &filled, const Array<String> &puzzle)
    {
        std::map<char, Cells> cells_of{ };

        if (filled.size() != puzzle.size())
            return false;
        for (std::size_t r = 0; r < puzzle.size(); r++) {
            if (filled[r].size() != puzzle[r].size())
                return false;
            for (std::size_t c = 0; c < puzzle[r].size(); c++) {
                if (filled[r][c] != puzzle[r][c] && (puzzle[r][c] != '.' || filled[r][c] == '*'))
                    return false;
                if (filled[r][c] != '*')
                    cells_of[filled[r][c]].push_back(Cell{ static_cast<int>(r), static_cast<int>(c) });
            }
        }
        for (const auto &entry : cells_of) {
            const auto piece = pieces().find(standard(entry.second));
            if (piece == pieces().end() || piece->second != entry.first)
                return false;
        }
        return true;
    }

    // ---- The pentomino solver ----

    String describe(const Pentomino::Result &result)
    {
        std::stringstream res{ };

        res << result.distinct << " of " << result.total;
        return res.str();
    }

    Array<String> box(const int height, const int width)
    {
        return Array<String>(height, String(width, '.'));
    }

    Array<String> skewed(const int height, const int width) // each row one cell further right
    {
        Array<String> res{ };

        for (int r = 0; r < height; r++)
            res.push_back(String(r, '*') + String(width, '.') + String(height - 1 - r, '*'));
        return res;
    }

    // Solutions up to rotation and reflection, and all of them. The boxes and the square
    // without its centre: en.wikipedia.org/wiki/Pentomino; the others:
    // puzzler.sourceforge.net/docs/pentominoes.html.
    void testPublishedCounts()
    {
        const Pentomino::Result sample = Pentomino::scanPuzzle("etc/pentomino1.txt").solve();
        Array<String> corners = box(8, 8);

        corners[0] = corners[7] = "*......*";
        checkEqual(describe(sample), "2339 of 9356", "etc/pentomino1.txt, 6 x 10");
        checkEqual(describe(Pentomino::scanPuzzle("etc/pentomino2.txt").solve()), "65 of 520", "etc/pentomino2.txt, 8 x 8 without its centre");
        checkEqual(describe(Pentomino{ box(12, 5) }.solve()), "1010 of 4040", "12 x 5");
        checkEqual(describe(Pentomino{ box(4, 15) }.solve()), "368 of 1472", "4 x 15");
        checkEqual(describe(Pentomino{ box(20, 3) }.solve()), "2 of 8", "20 x 3");
        checkEqual(describe(Pentomino{ box(2, 30) }.solve()), "0 of 0", "2 x 30");
        checkEqual(describe(Pentomino{ corners }.solve()), "2170 of 17360", "8 x 8 without its corners");
        checkEqual(describe(Pentomino{ skewed(3, 20) }.solve()), "2 of 4", "3 x 20, skewed");
        checkEqual(describe(Pentomino{ skewed(4, 15) }.solve()), "138 of 276", "4 x 15, skewed");
        checkEqual(describe(Pentomino{ skewed(5, 12) }.solve()), "233 of 466", "5 x 12, skewed");
        checkEqual(describe(Pentomino{ skewed(6, 10) }.solve()), "156 of 312", "6 x 10, skewed");

        checkEqual(describe(Pentomino::scanPuzzle("etc/pentomino3.txt").solve()), "1 of 1", "etc/pentomino3.txt, 6 x 10 with three letters given");

        // A solution, given in full, is a puzzle with that one solution.
        const bool filled = fills(sample.first, box(6, 10));
        check(filled, "the first solution of 6 x 10");
        if (filled) {
            const Pentomino::Result again = Pentomino{ sample.first }.solve();
            check(describe(again) == "1 of 1" && again.first == sample.first, "a solution given in full");
        }
    }

    void testAgainstPlainSearch()
    {
        std::mt19937 rng{ 20261222u };
        const auto below = [&](const int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
        const char LETTERS[] = "FILNPTUVWXYZ";
        int tried = 0, agreed = 0, mix[3] = { 0, 0, 0 }, by_symmetry[9] = { }, unchanged = 0, with_letters = 0;

        while (tried < 2000) {
            const int height = 1 + below(8), width = 1 + below(8);
            const bool square = (height == width);
            Array<String> rows = box(height, width);
            int cells = height * width;

            if (cells < 5 || cells > 40)
                continue;
            // Holes at random. With `turns`, each comes with its turned and reflected
            // copies, so that the board has these symmetries.
            const int turns = below(8); // bits: a half turn, a reflection, a quarter turn if the board is square
            const int target = 5 * std::max(1, std::min(cells, 30) / 5 - below(3));
            for (int tries = 0; tries < 200 && (cells > target || cells % 5 != 0); tries++) {
                std::set<Cell> copies{ Cell{ below(height), below(width) } };
                for (std::size_t size = 0; size < copies.size(); ) { // until there are no new ones
                    size = copies.size();
                    for (const Cell &cell : Cells(copies.begin(), copies.end())) {
                        const int r = cell.first, c = cell.second;
                        if (turns & 1)
                            copies.insert(Cell{ height - 1 - r, width - 1 - c });
                        if (turns & 2)
                            copies.insert(Cell{ r, width - 1 - c });
                        if ((turns & 4) && square)
                            copies.insert(Cell{ c, height - 1 - r });
                    }
                }
                for (const Cell &hole : copies)
                    if (rows[hole.first][hole.second] == '.') {
                        rows[hole.first][hole.second] = '*';
                        cells--;
                    }
            }
            if (cells == 0 || cells % 5 != 0)
                continue;

            Array<Array<String>> solutions = solvePlain(rows);
            if (solutions.empty() && below(4) > 0) // most boards with random holes cannot be filled
                continue;
            if (below(3) == 0) { // give some cells: letters of a solution, or any letters
                const Array<String> source = (solutions.empty() || below(4) == 0 ? Array<String>{ } : solutions[rng() % solutions.size()]);
                for (int k = 1 + below(4); k > 0; k--) {
                    const int r = below(height), c = below(width);
                    if (rows[r][c] == '.')
                        rows[r][c] = (source.empty() ? LETTERS[below(12)] : source[r][c]);
                }
                solutions = solvePlain(rows);
                with_letters++;
            }

            // The symmetries of the board, and the solutions that they turn into each other.
            const Array<String> board = crop(rows);
            const Array<Array<String>> turned = pictures(board);
            std::set<Array<String>> kinds{ };
            int symmetries = 0;
            bool some_unchanged = false;
            for (const Array<String> &picture : turned)
                symmetries += (picture == board ? 1 : 0);
            for (const Array<String> &solution : solutions) {
                const Array<Array<String>> images = pictures(crop(solution));
                Array<String> smallest = images[0];
                for (std::size_t t = 1; t < images.size(); t++)
                    if (turned[t] == board) {
                        smallest = std::min(smallest, images[t]);
                        some_unchanged = some_unchanged || images[t] == images[0];
                    }
                kinds.insert(smallest);
            }

            const Pentomino::Result result = Pentomino{ rows }.solve();
            const bool ok = (result.total == solutions.size() && result.distinct == kinds.size()
                             && (result.total == 0 ? result.first.empty() : fills(result.first, rows)));
            tried++;
            agreed += ok ? 1 : 0;
            mix[std::min<std::size_t>(kinds.size(), 2)]++;
            by_symmetry[symmetries]++;
            unchanged += some_unchanged ? 1 : 0;
            if (!ok) {
                std::stringstream what{ };
                what << "the pentomino search finds " << describe(result) << " solutions, but the plain search " << kinds.size() << " of " << solutions.size() << ":\n" << Pentomino::show(rows);
                check(false, what.str());
            }
        }
        std::printf("pentominoes: %d random boards of 5 to 30 cells (%d with one solution, %d with more, %d with none; %d with letters given), %d agree\n",
                    tried, mix[1], mix[2], mix[0], with_letters, agreed);
        std::printf("             %d without a symmetry, %d with 2, %d with 4 and %d with 8; %d where a solution looks the same after one\n",
                    by_symmetry[1], by_symmetry[2], by_symmetry[4], by_symmetry[8], unchanged);
        check(tried == agreed, "every random board agrees with the plain search");
        check(by_symmetry[2] > 100 && by_symmetry[4] > 100 && by_symmetry[8] > 20 && unchanged > 20 && mix[0] > 100 && mix[1] > 100 && mix[2] > 100,
              "the random boards are of every kind");
    }

    // Each piece alone fills a board of its shape, in one way however the board is turned.
    void testPieces()
    {
        check(pieces().size() == 12, "the reference has 12 different pieces");
        for (const auto &piece : pieces()) {
            Array<String> rows(5, String(5, '*')), filled = rows;
            for (const Cell &cell : piece.first) {
                rows[cell.first][cell.second] = '.';
                filled[cell.first][cell.second] = piece.second;
            }
            for (const Array<String> &picture : pictures(rows))
                checkEqual(describe(Pentomino{ picture }.solve()), "1 of 1", String{ "the board of the shape of " } + piece.second);
            check(Pentomino{ rows }.solve().first == filled, String{ "the board of the shape of " } + piece.second + " takes that piece");
        }
    }

    String menuEntry(const String &board)
    {
        const String name = "build/pentomino test 1.txt"; // `make test` runs in the repository
        std::ofstream{ name } << board;
        std::stringstream in{ "\"" + name + "\"\n" }, out{ };
        std::streambuf *const old_in = std::cin.rdbuf(in.rdbuf());
        std::streambuf *const old_out = std::cout.rdbuf(out.rdbuf());

        scratch::pentomino();
        std::cin.rdbuf(old_in);
        std::cout.rdbuf(old_out);
        std::remove(name.c_str());
        return out.str();
    }

    void testMenu()
    {
        const String prompt = "Enter the file name of the pentomino board: ";

        checkEqual(menuEntry(".\n.\n.\n.\n.\n"), prompt + "\n.\n.\n.\n.\n.\n\nSearching for every solution...\n"
                   "The puzzle has one solution:\n\nI\nI\nI\nI\nI\n\nThe search placed a piece 1 time.\n", "menu #7: one solution");
        checkEqual(menuEntry(".....\n.....\n"), prompt + "\n. . . . .\n. . . . .\n\nSearching for every solution...\n"
                   "the puzzle has no solution...\n\nThe search placed a piece 10 times.\n", "menu #7: no solution");
        check(menuEntry("...\n...\n...\n...\n...\n").find("\nThe puzzle has 7 solutions, or 28 with their rotations and reflections.\nThe first one found:\n\n") != String::npos, "menu #7: several solutions");
        checkEqual(menuEntry("....\n"), prompt + "***Pentomino::scanPuzzle(): the board has 4 cells to fill, but pentominoes cover 5 each...\nAbort...\n", "menu #7: a mistake in the file");
    }
}

int main()
{
    testExactCover();
    testExactCoverStaysIntact();
    testDeepSolution();
    testExactCoverAgainstBruteForce();
    testSudokuAsExactCover();
    testFiles();
    testPieces();
    testPublishedCounts();
    testAgainstPlainSearch();
    testMenu();
    std::printf("cover_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
