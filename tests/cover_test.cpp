// Host tests of the exact cover engine. Run with `make test`.
//   - src/exactcover.hpp: an example of Knuth's, problems without items or options, options
//     that are refused, stopping early, the n queens, and random small problems against a
//     search over every set of options;
//   - the same engine as a second sudoku solver, against Sudoku::solve().

#include "exactcover.hpp"

#include <algorithm>
#include <cstdio>
#include <random>
#include <set>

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
        strict.addOption({ 0, 1 });
        strict.addOption({ 1, 0, 2 });
        check(solutionsOf(strict, repeated) == Solutions{ { 0 }, { 1 } }, "a refused option leaves no trace");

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
}

int main()
{
    testExactCover();
    testExactCoverAgainstBruteForce();
    testSudokuAsExactCover();
    std::printf("cover_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
