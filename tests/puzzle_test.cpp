// Host tests of the puzzle files, the file name prompt and the nonogram and sudoku
// searches. Run with `make test`.
//   - nonogram, 15-puzzle and sudoku files: what the parsers accept (byte order marks,
//     Windows line ends, spaces, blank lines) and the message, with its line, for each
//     mistake;
//   - scratch::askFileName(): spaces and quotes;
//   - show() for a puzzle with too few cells, and MaxHeap with values that throw;
//   - the nonogram verdicts (unique, more than one, none, and classic mode's "cannot
//     solve") and the text the menu prints for each, and the same for sudoku;
//   - the nonogram search against a brute-force count of the solutions of thousands of
//     small random puzzles, some with clues swapped so that they have no solution, and
//     the sudoku search against a plain backtracking count on random puzzles.

#include "scratch.hpp"
#include "maxheap.hpp"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <random>
#include <type_traits>

namespace
{
    typedef Nonogram::Solver Solver;
    static_assert(!std::is_constructible<Solver, const Array<Array<int>> &, const Array<Array<int>> &, Solver::Mode>::value, "only mkSolver() makes a solver, as it checks the clues");
    typedef Solver::Verdict Verdict;
    typedef Solver::Mode Mode;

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

    const char SAMPLE[] = // etc/nonogrampuzzle1.txt
        "rows\n6\n2 2\n2 2\n2\n2\n4\n2\n0\n2\n2\n"
        "cols\n0\n2\n3\n1\n1 2 2\n1 2 2\n1 1\n6\n4\n0\nend\n";

    const char SAMPLE_BOARD[] =
        "..######..\n"
        ".##....##.\n"
        ".##....##.\n"
        ".......##.\n"
        ".......##.\n"
        "....####..\n"
        "....##....\n"
        "..........\n"
        "....##....\n"
        "....##....\n";

    String solveText(const String &text, const Mode mode)
    {
        std::stringstream in{ text };
        try {
            return Nonogram::readPuzzle(in).mkSolver(mode).solve();
        }
        catch (const std::exception &e) {
            return e.what();
        }
    }

    String nonogramError(const String &text)
    {
        std::stringstream in{ text };
        try {
            Nonogram::readPuzzle(in);
            return "(no error)";
        }
        catch (const Nonogram::Exception &e) {
            return e.what();
        }
    }

    String fifteenError(const String &text)
    {
        std::stringstream in{ text };
        try {
            FifteenPuzzle::readPuzzle(in);
            return "(no error)";
        }
        catch (const FifteenPuzzle::Exception &e) {
            return e.what();
        }
    }

    String replaceAll(String text, const String &from, const String &to)
    {
        for (std::size_t at = text.find(from); at != String::npos; at = text.find(from, at + to.size()))
            text.replace(at, from.size(), to);
        return text;
    }

    void testNonogramFiles()
    {
        const String plain = solveText(SAMPLE, Mode::fast);
        const String err = "***Nonogram::scanPuzzle(): ";

        checkEqual(plain, String{ SAMPLE_BOARD } + "\nThis is the only solution.\n", "the sample puzzle, fast mode");
        checkEqual(solveText(SAMPLE, Mode::classic), String{ SAMPLE_BOARD } + "\n", "the sample puzzle, classic mode");

        // Layouts that must read the same as the plain file.
        checkEqual(solveText("\xEF\xBB\xBF" + String{ SAMPLE }, Mode::fast), plain, "a UTF-8 byte order mark");
        checkEqual(solveText(replaceAll(SAMPLE, "\n", "\r\n"), Mode::fast), plain, "Windows line ends");
        checkEqual(solveText(replaceAll(SAMPLE, "\n", " \t \n"), Mode::fast), plain, "spaces and tabs at the ends of lines");
        checkEqual(solveText(replaceAll(SAMPLE, "2 2\n", "  2\t 2\n\n"), Mode::fast), plain, "blank lines and tabs between numbers");
        checkEqual(solveText("A heart\nby me\n\n" + String{ SAMPLE } + "notes after end\n1 2 x\n", Mode::fast), plain, "lines before rows and after end");
        checkEqual(solveText(replaceAll(SAMPLE, "end\n", "end"), Mode::fast), plain, "no line end after end");

        // Mistakes, each reported with its line.
        checkEqual(nonogramError("rows\n1\n2,2\ncols\n1\nend\n"), err + "line 3: \"2,2\" is not a block length...\n", "a comma");
        checkEqual(nonogramError("rows\n1\n2 x\ncols\n1\nend\n"), err + "line 3: \"x\" is not a block length...\n", "a letter");
        checkEqual(nonogramError("rows\n1\n-1\ncols\n1\nend\n"), err + "line 3: a block length cannot be negative...\n", "a negative length");
        checkEqual(nonogramError("rows\n2147483647\ncols\n1\nend\n"), err + "line 2: row 1 needs 2147483647 cells, but a row has 1...\n", "the longest block an int can hold");
        checkEqual(nonogramError("rows\n2147483647 2147483647\ncols\n2147483647 2147483647\nend\n"), err + "line 2: row 1 needs 4294967295 cells, but a row has 1...\n", "a clue too long for an int");
        check(!Nonogram{ { { INT_MAX, INT_MAX } }, { { INT_MAX, INT_MAX } } }.isWellFormed(), "the same puzzle without a file");
        checkEqual(nonogramError("rows\n1\n0 2\ncols\n1\nend\n"), err + "line 3: 0 must stand alone: it is the clue of a line with no black cells...\n", "0 with other numbers");
        checkEqual(nonogramError("rows\n99999999999\ncols\n1\nend\n"), err + "line 2: \"99999999999\" is not a block length...\n", "a number too large for int");
        checkEqual(nonogramError("1\n2\n"), err + "the file has no line \"rows\"...\n", "no rows");
        checkEqual(nonogramError("Rows\n1\ncols\n1\nend\n"), err + "the file has no line \"rows\"...\n", "a misspelt rows");
        checkEqual(nonogramError("rows\n1\n1\n"), err + "the file has no line \"cols\" after \"rows\"...\n", "no cols");
        checkEqual(nonogramError("rows\n1\ncols\n1\n"), err + "the file has no line \"end\" after \"cols\"...\n", "no end");
        checkEqual(nonogramError("rows\n\ncols\n1\nend\n"), err + "line 3: no row clues between \"rows\" and \"cols\"...\n", "no row clues");
        checkEqual(nonogramError("rows\n1\ncols\nend\n"), err + "line 4: no column clues between \"cols\" and \"end\"...\n", "no column clues");
        checkEqual(nonogramError("rows\n1\n3 1\ncols\n1\n1\n1\n1\nend\n"), err + "line 3: row 2 needs 5 cells, but a row has 4...\n", "a row clue too long");
        checkEqual(nonogramError("rows\n1\n1\ncols\n0\n\n3\nend\n"), err + "line 7: column 2 needs 3 cells, but a column has 2...\n", "a column clue too long");
        checkEqual(nonogramError("rows\n1\n1\ncols\n1\n2\nend\n"), err + "the row clues add up to 2 black cells, but the column clues to 3...\n", "totals that differ");
        checkEqual(nonogramError(String{ "\xFF\xFEr\0o\0w\0s\0\n\0", 12 }), err + "the file is UTF-16 text; save it as ANSI or UTF-8...\n", "a UTF-16 file");
        checkEqual(nonogramError(""), err + "the file has no line \"rows\"...\n", "an empty file");
    }

    void testFifteenFiles()
    {
        const String err = "***FifteenPuzzle::scanPuzzle(): ";
        std::stringstream in{ "\xEF\xBB\xBF" "13  1  0  4\r\n 2  9  5 11 \r\n\r\n14  8 12  3\r\n 7 15  6 10\r\n" };

        checkEqual(FifteenPuzzle::readPuzzle(in).show(), "13  1  _  4\n 2  9  5 11\n14  8 12  3\n 7 15  6 10\n", "a 15-puzzle with a byte order mark and Windows line ends");
        checkEqual(fifteenError("1 2 3 4\n5 x 7 8\n"), err + "line 2: \"x\" is not a number...\n", "a 15-puzzle with a letter");
        checkEqual(fifteenError("1 2 3 16\n"), err + "line 1: 16 is not a tile (the tiles are 1 to 15, and 0 is the blank)...\n", "a 15-puzzle with 16");
        checkEqual(fifteenError("5 1 2 3\n4 6 7 8\n9 10 5 11\n"), err + "line 3: 5 appears twice (also on line 1)...\n", "a 15-puzzle with a tile twice");
        checkEqual(fifteenError("1 2 3 4\n5 6 7 8\n9 10 11 12\n13 14 15\n"), err + "the file has 15 numbers, but a 15-puzzle has 16 cells (0 is the blank)...\n", "a 15-puzzle with 15 numbers");
        checkEqual(fifteenError("1 2 3 4\n5 6 7 8\n9 10 11 12\n13 14 15 0\n\n0\n"), err + "line 6: more than 16 numbers...\n", "a 15-puzzle with 17 numbers");
    }

    String askWith(const String &typed)
    {
        std::stringstream in{ typed }, out{ };
        std::streambuf *const old_in = std::cin.rdbuf(in.rdbuf());
        std::streambuf *const old_out = std::cout.rdbuf(out.rdbuf());
        const String name = scratch::askFileName("name: ");

        std::cin.rdbuf(old_in);
        std::cout.rdbuf(old_out);
        return name;
    }

    template <typename PUZZLE>
    String showError(const PUZZLE &puzzle)
    {
        try {
            puzzle.show();
            return "(no error)";
        }
        catch (const typename PUZZLE::Exception &e) {
            return e.what();
        }
    }

    void testShow() // of puzzles that are not from a file, with too few cells to show
    {
        checkEqual(showError(FifteenPuzzle{ { 1, 2, 3 } }), "***FifteenPuzzle::show(): puzzle ill-formed...\n", "a 15-puzzle of 3 cells");
        checkEqual(showError(Sudoku{ { 1, 2, 3 } }), "***Sudoku::show(): puzzle ill-formed...\n", "a sudoku of 3 cells");
        checkEqual(showError(Sudoku{ Array<int>(81, 0) }), "(no error)", "an empty sudoku");
    }

    struct Fragile { // a value whose assignment throws once, after `left` more of them
        static int left;
        int value;
        Fragile(const int value)
            : value{ value }
        {
        }
        Fragile(const Fragile &other) = default;
        Fragile &operator=(const Fragile &other)
        {
            if (left-- == 0)
                throw std::runtime_error{ "from an assignment" };
            value = other.value;
            return *this;
        }
    };

    int Fragile::left = -1;

    // Whichever assignment of a push() or a pop() throws first, the heap must be as before.
    void testHeap()
    {
        for (int step = 0; step < 2; step++) {
            MaxHeap<Fragile, 4> heap{ [](const Fragile &a, const Fragile &b) { return a.value > b.value; }, Fragile{ -1 } };
            String res{ };
            bool threw = false;

            for (const int value : { 2, 3, 1 })
                heap.push(Fragile{ value });
            Fragile::left = 0;
            try {
                if (step == 0)
                    heap.push(Fragile{ 4 });
                else
                    heap.pop();
            }
            catch (const std::runtime_error &) {
                threw = true;
            }
            Fragile::left = -1;
            while (!heap.isEmpty())
                res += IntegerHelper::showIntegers({ heap.pop().value }) + " ";
            checkEqual(res, "3 2 1 ", step == 0 ? "a push() that throws adds nothing to a heap" : "a pop() that throws takes nothing from it");
            check(threw, "the assignment throws");
        }
    }

    void testFileNames()
    {
        const String name = "build/puzzle test 1.txt"; // `make test` runs in the repository
        std::ofstream{ name } << SAMPLE;

        checkEqual(askWith("puzzle.txt\n"), "puzzle.txt", "a plain name");
        checkEqual(askWith("  my puzzle.txt \r\n"), "my puzzle.txt", "spaces inside a name are kept, around it dropped");
        checkEqual(askWith("\"C:\\My Puzzles\\heart.txt\"\n"), "C:\\My Puzzles\\heart.txt", "quotes from Copy as path");
        checkEqual(askWith("'/home/me/my puzzle.txt' \n"), "/home/me/my puzzle.txt", "single quotes from a dragged file");
        checkEqual(askWith("\"half quoted.txt\n"), "\"half quoted.txt", "an unmatched quote stays");
        checkEqual(askWith(""), "", "no input at all");
        try {
            Nonogram::scanPuzzle(askWith("\"" + name + "\"\n").c_str());
            check(true, "");
        }
        catch (const std::exception &e) {
            check(false, String{ "opening a file whose name has spaces: " } + e.what());
        }
        try {
            Nonogram::scanPuzzle("build/no such file.txt");
            check(false, "a missing file must not open");
        }
        catch (const Nonogram::Exception &e) {
            checkEqual(e.what(), "***Nonogram::scanPuzzle(): cannot open \"build/no such file.txt\"...\n", "a missing file");
        }
        try {
            FifteenPuzzle::scanPuzzle("");
            check(false, "an empty name must not open");
        }
        catch (const FifteenPuzzle::Exception &e) {
            checkEqual(e.what(), "***FifteenPuzzle::scanPuzzle(): no file name...\n", "an empty file name");
        }

        // The whole menu entry: the name is read from the console with its spaces.
        std::stringstream in{ "  \"" + name + "\"\n" }, out{ };
        std::streambuf *const old_in = std::cin.rdbuf(in.rdbuf());
        std::streambuf *const old_out = std::cout.rdbuf(out.rdbuf());
        scratch::solvenonogram(Mode::fast);
        std::cin.rdbuf(old_in);
        std::cout.rdbuf(old_out);
        check(out.str().find(SAMPLE_BOARD) != String::npos, "menu #3 solves a file whose name has spaces:\n" + out.str());
        std::remove(name.c_str());
    }

    void testVerdicts()
    {
        // Two solutions: the two diagonals.
        checkEqual(solveText("rows\n1\n1\ncols\n1\n1\nend\n", Mode::fast),
                   "The puzzle has more than one solution. Two of them:\n\n#.\n.#\n\n.#\n#.\n\n", "two solutions");
        // Line logic decides nothing here, but only one picture fits.
        const String only = "rows\n1 1\n1\n2\ncols\n1\n1\n1\n2\nend\n";
        checkEqual(solveText(only, Mode::classic), "cannot solve the puzzle by line logic alone (the fast mode searches further)...\n", "classic mode stops");
        checkEqual(solveText(only, Mode::fast), "#..#\n...#\n.##.\n\nThis is the only solution. Line logic alone left 8 cells open.\n", "fast mode finds the only solution");
        // Line logic finds no contradiction here, but there is no solution.
        const String none = "rows\n2\n2\n3 1\n3\n1\n2\n1\n1\n2\n1\n1 1\ncols\n1 2 2\n4 1\n3 1 2\n2\n1 2\nend\n";
        checkEqual(solveText(none, Mode::classic), "cannot solve the puzzle by line logic alone (the fast mode searches further)...\n", "classic mode stops again");
        checkEqual(solveText(none, Mode::fast), "the puzzle has no solution...\n", "fast mode proves there is no solution");
        // Line logic alone finds the contradiction: the first row fills the second column.
        checkEqual(solveText("rows\n2\n0\ncols\n2\n0\nend\n", Mode::classic), "the puzzle has no solution...\n", "a contradiction found by line logic");
        checkEqual(solveText("rows\n2\n0\ncols\n2\n0\nend\n", Mode::fast), "the puzzle has no solution...\n", "the same in fast mode");
    }

    // ---- The brute-force reference: every combination of row placements. ----

    void placements(const Array<int> &clue, const int len, const std::size_t b, const int start, const unsigned mask, Array<unsigned> &out)
    {
        int rest = 0;

        if (b == clue.size()) {
            out.push_back(mask);
            return;
        }
        for (std::size_t i = b; i < clue.size(); i++)
            rest += clue[i] + (i > b ? 1 : 0);
        for (int s = start; s + rest <= len; s++) {
            unsigned m = mask;
            for (int x = s; x < s + clue[b]; x++)
                m |= 1u << x;
            placements(clue, len, b + 1, s + clue[b] + 1, m, out);
        }
    }

    bool columnCanFit(const Array<int> &clue, const Array<unsigned> &rows, const int j, const int height)
    {
        std::size_t b = 0;
        int run = 0, need = 0;

        for (const unsigned row : rows) {
            if (row >> j & 1u) {
                if (b >= clue.size() || ++run > clue[b])
                    return false;
            }
            else if (run > 0) {
                if (run != clue[b])
                    return false;
                b++;
                run = 0;
            }
        }
        for (std::size_t i = b; i < clue.size(); i++)
            need += clue[i] + (i > b ? 1 : 0);
        return need - run <= height - static_cast<int>(rows.size());
    }

    void countSolutions(const Array<Array<unsigned>> &row_options, const Array<Array<int>> &cols, Array<unsigned> &rows,
                        Array<Array<unsigned>> &found)
    {
        if (found.size() == 2)
            return;
        if (rows.size() == row_options.size()) {
            found.push_back(rows);
            return;
        }
        for (const unsigned option : row_options[rows.size()]) {
            bool ok = true;
            rows.push_back(option);
            for (std::size_t j = 0; j < cols.size() && ok; j++)
                ok = columnCanFit(cols[j], rows, static_cast<int>(j), static_cast<int>(row_options.size()));
            if (ok)
                countSolutions(row_options, cols, rows, found);
            rows.pop_back();
        }
    }

    Array<int> runs(const Array<int> &line)
    {
        Array<int> res{ };
        int run = 0;

        for (const int cell : line) {
            if (cell)
                run++;
            else if (run > 0) {
                res.push_back(run);
                run = 0;
            }
        }
        if (run > 0)
            res.push_back(run);
        return res;
    }

    String fileText(const Array<Array<int>> &rows, const Array<Array<int>> &cols)
    {
        std::stringstream text{ };

        text << "rows\n";
        for (const Array<int> &clue : rows)
            text << (clue.empty() ? "0" : IntegerHelper::showIntegers(clue)) << '\n';
        text << "cols\n";
        for (const Array<int> &clue : cols)
            text << (clue.empty() ? "0" : IntegerHelper::showIntegers(clue)) << '\n';
        text << "end\n";
        return text.str();
    }

    void testAgainstBruteForce()
    {
        std::mt19937 rng{ 20261221u };
        int tried = 0, agreed = 0, mix[3] = { 0, 0, 0 };

        for (int t = 0; t < 4000; t++) {
            const int m = 1 + static_cast<int>(rng() % 7), n = 1 + static_cast<int>(rng() % 7);
            const int density = 30 + static_cast<int>(rng() % 41); // percent
            Array<Array<int>> picture(m, Array<int>(n, 0)), rows{ }, cols{ };

            for (int i = 0; i < m; i++)
                for (int j = 0; j < n; j++)
                    picture[i][j] = (static_cast<int>(rng() % 100) < density ? 1 : 0);
            for (int i = 0; i < m; i++)
                rows.push_back(runs(picture[i]));
            for (int j = 0; j < n; j++) {
                Array<int> column{ };
                for (int i = 0; i < m; i++)
                    column.push_back(picture[i][j]);
                cols.push_back(runs(column));
            }
            if (rng() % 3 == 0 && m > 1) // swapped clues keep the totals but often leave no solution
                std::swap(rows[rng() % m], rows[rng() % m]);
            if (rng() % 4 == 0 && n > 1)
                std::swap(cols[rng() % n], cols[rng() % n]);

            Array<Array<unsigned>> row_options(m), found{ };
            Array<unsigned> partial{ };
            for (int i = 0; i < m; i++)
                placements(rows[i], n, 0, 0, 0u, row_options[i]);
            countSolutions(row_options, cols, partial, found);

            const String text = fileText(rows, cols);
            std::stringstream in{ text };
            Solver fast = Nonogram::readPuzzle(in).mkSolver(Mode::fast);
            const Verdict verdict = fast.run();
            const Verdict expected = (found.empty() ? Verdict::none : found.size() == 1 ? Verdict::unique : Verdict::multiple);
            bool ok = (verdict == expected);

            // A solver can run again, with the same answer.
            const Array<Array<Solver::Cell>> solutions = fast.solutions();
            const std::size_t guesses = fast.guessCount();
            ok = ok && fast.run() == verdict && fast.solutions() == solutions && fast.guessCount() == guesses;

            // Every board reported must be a solution, and two of them must differ.
            for (const Array<Solver::Cell> &board : fast.solutions()) {
                for (int i = 0; i < m && ok; i++) {
                    Array<int> line{ };
                    for (int j = 0; j < n; j++)
                        line.push_back(board[i * n + j] == Solver::BLACK ? 1 : 0);
                    ok = (runs(line) == rows[i]);
                }
                for (int j = 0; j < n && ok; j++) {
                    Array<int> line{ };
                    for (int i = 0; i < m; i++)
                        line.push_back(board[i * n + j] == Solver::BLACK ? 1 : 0);
                    ok = (runs(line) == cols[j]);
                }
            }
            if (ok && fast.solutions().size() == 2)
                ok = (fast.solutions()[0] != fast.solutions()[1]);

            // Classic mode: line logic alone either agrees or stops.
            std::stringstream again{ text };
            Solver classic = Nonogram::readPuzzle(again).mkSolver(Mode::classic);
            const Verdict line_logic = classic.run();
            ok = ok && classic.run() == line_logic && classic.solutions().size() == (line_logic == Verdict::unique ? 1u : 0u);
            if (line_logic == Verdict::unique)
                ok = ok && expected == Verdict::unique && classic.solutions()[0] == fast.solutions()[0];
            else if (line_logic != Verdict::unknown)
                ok = ok && line_logic == expected;

            tried++;
            agreed += ok ? 1 : 0;
            mix[static_cast<int>(expected)]++;
            if (!ok)
                check(false, "the search disagrees with the brute-force count on\n" + text);
        }
        std::printf("brute force: %d random puzzles up to 7x7 (%d with one solution, %d with more, %d with none), %d agree\n",
                    tried, mix[0], mix[1], mix[2], agreed);
        check(tried == agreed, "every random puzzle agrees");
    }

    // ---- Sudoku ----

    const char SUDOKU_SAMPLE[] = // etc/sudoku1.txt
        "5 3 . | . 7 . | . . .\n"
        "6 . . | 1 9 5 | . . .\n"
        ". 9 8 | . . . | . 6 .\n"
        "------+-------+------\n"
        "8 . . | . 6 . | . . 3\n"
        "4 . . | 8 . 3 | . . 1\n"
        "7 . . | . 2 . | . . 6\n"
        "------+-------+------\n"
        ". 6 . | . . . | 2 8 .\n"
        ". . . | 4 1 9 | . . 5\n"
        ". . . | . 8 . | . 7 9\n";

    const char SUDOKU_SAMPLE_SOLUTION[] = "534678912672195348198342567859761423426853791713924856961537284287419635345286179";

    Sudoku readSudoku(const String &text)
    {
        std::stringstream in{ text };
        return Sudoku::readPuzzle(in);
    }

    String sudokuError(const String &text)
    {
        try {
            readSudoku(text);
            return "(no error)";
        }
        catch (const Sudoku::Exception &e) {
            return e.what();
        }
    }

    String digits(const Array<int> &cells)
    {
        String res{ };

        for (const int d : cells)
            res += static_cast<char>('0' + d);
        return res;
    }

    // Every row, column and box holds 1 to 9, and every clue is kept.
    bool solves(const Array<int> &solution, const Array<int> &clues)
    {
        if (solution.size() != 81)
            return false;
        for (int u = 0; u < 27; u++) {
            int seen = 0;
            for (int k = 0; k < 9; k++) {
                const int cell = (u < 9 ? 9 * u + k : u < 18 ? 9 * k + u - 9 : 27 * ((u - 18) / 3) + 3 * ((u - 18) % 3) + 9 * (k / 3) + k % 3);
                if (solution[cell] < 1 || solution[cell] > 9)
                    return false;
                seen |= 1 << solution[cell];
            }
            if (seen != 0x3FE)
                return false;
        }
        for (int c = 0; c < 81; c++)
            if (clues[c] != 0 && clues[c] != solution[c])
                return false;
        return true;
    }

    void testSudokuFiles()
    {
        const String err = "***Sudoku::scanPuzzle(): ";
        const String shown = readSudoku(SUDOKU_SAMPLE).show();
        const String row9 = "53..7....6..195....98....6.8...6...34..8.3..17...2...6.6....28....419..5....8..79";

        checkEqual(shown, SUDOKU_SAMPLE, "show() writes what readPuzzle() reads");
        checkEqual(readSudoku(row9 + "\n").show(), shown, "the 81 cells on one line");
        checkEqual(readSudoku("\xEF\xBB\xBF# a comment\r\n" + replaceAll(row9, ".", "0") + "\r\n\r\n").show(), shown,
                   "a byte order mark, a comment, Windows line ends, 0 for an empty cell");
        {
            String lines{ };
            for (int r = 0; r < 9; r++)
                lines += "  " + row9.substr(9 * r, 9) + "\t\n";
            checkEqual(readSudoku(lines).show(), shown, "nine lines of nine cells, with spaces and tabs");
        }
        checkEqual(sudokuError(replaceAll(SUDOKU_SAMPLE, "6 . . | 1", "6 x . | 1")), err + "line 2: \"x\" is not a digit or . (an empty cell)...\n", "a letter");
        checkEqual(sudokuError("53..7....\xE2\x80\xA6" + row9.substr(9) + "\n"), err + "line 1: a character that is not a digit or . (an empty cell)...\n", "a character that is not ASCII");
        checkEqual(sudokuError(row9 + "\n1\n"), err + "line 2: more than 81 cells...\n", "82 cells");
        checkEqual(sudokuError(row9.substr(1) + "\n"), err + "the file has 80 cells, but a sudoku has 81...\n", "80 cells");
        checkEqual(sudokuError(""), err + "the file has 0 cells, but a sudoku has 81...\n", "an empty file");
        checkEqual(sudokuError(replaceAll(SUDOKU_SAMPLE, ". 9 8 | . . .", ". 9 8 | 5 . .")), err + "line 3: 5 at row 3, column 4 is already in its box (line 2)...\n", "a digit twice in a box");
        checkEqual(sudokuError(replaceAll(SUDOKU_SAMPLE, "5 3 . | . 7 .", "5 3 . | . 7 3")), err + "line 1: 3 at row 1, column 6 is already in row 1 (line 1)...\n", "a digit twice in a row");
        checkEqual(sudokuError(replaceAll(SUDOKU_SAMPLE, ". . . | . 8 . | . 7 9", ". . . | . 8 . | . 7 1")), err + "line 11: 1 at row 9, column 9 is already in column 9 (line 6)...\n", "a digit twice in a column");
        checkEqual(sudokuError(String{ "\xFF\xFE" "5\0" "3\0", 6 }), err + "the file is UTF-16 text; save it as ANSI or UTF-8...\n", "a UTF-16 file");
    }

    void testSudokuVerdicts()
    {
        const Sudoku::Result sample = readSudoku(SUDOKU_SAMPLE).solve();
        check(sample.verdict == Sudoku::Verdict::unique && sample.solutions.size() == 1 && digits(sample.solutions[0]) == SUDOKU_SAMPLE_SOLUTION
              && sample.open_cells == 0 && sample.guesses == 0, "the sample: one solution, by singles alone");

        // etc/sudoku2.txt: unique, but singles alone leave cells open.
        const String hard = "4..57........41...2.........2.8.......3...5.8.5...3.17..6..94.3....1.9..7....8...";
        const Sudoku::Result guessed = readSudoku(hard).solve();
        check(guessed.verdict == Sudoku::Verdict::unique && guessed.solutions.size() == 1 && guessed.open_cells == 53 && guessed.guesses > 0
              && digits(guessed.solutions[0]) == "461572839385941762279386145127865394643197528958423617816259473532714986794638251",
              "a puzzle that needs guesses");

        const Sudoku::Result empty = readSudoku(String(81, '.')).solve();
        check(empty.verdict == Sudoku::Verdict::multiple && empty.solutions.size() == 2 && empty.solutions[0] != empty.solutions[1]
              && solves(empty.solutions[0], Array<int>(81, 0)) && solves(empty.solutions[1], Array<int>(81, 0)), "the empty grid: two different solutions");

        // No clue clashes, but the first row needs a 9 that its last column already has.
        check(readSudoku("12345678.\n........9\n" + String(63, '.')).solve().verdict == Sudoku::Verdict::none, "no candidate left for a cell");
        // No solution, and only the search finds out.
        const Sudoku::Result none = readSudoku("360400000900200060050607800403506981000000300086010200000000610000050438000800009").solve();
        check(none.verdict == Sudoku::Verdict::none && none.solutions.empty() && none.guesses > 0, "no solution, found by the search");

        // The whole menu entry.
        const String name = "build/sudoku test 1.txt";
        std::ofstream{ name } << hard << '\n';
        std::stringstream in{ "\"" + name + "\"\n" }, out{ };
        std::streambuf *const old_in = std::cin.rdbuf(in.rdbuf());
        std::streambuf *const old_out = std::cout.rdbuf(out.rdbuf());
        scratch::sudoku();
        std::cin.rdbuf(old_in);
        std::cout.rdbuf(old_out);
        check(out.str().find("4 6 1 | 5 7 2 | 8 3 9\n") != String::npos
              && out.str().find("This is the only solution. Singles alone left 53 cells open; the search made ") != String::npos,
              "menu #5 solves a file whose name has spaces:\n" + out.str());
        std::remove(name.c_str());
    }

    // ---- The reference for sudoku: plain backtracking over the cells in order. ----

    bool fits(const Array<int> &grid, const int cell, const int d)
    {
        const int r = cell / 9, c = cell % 9, br = r / 3 * 3, bc = c / 3 * 3;

        for (int k = 0; k < 9; k++)
            if (grid[9 * r + k] == d || grid[9 * k + c] == d || grid[9 * (br + k / 3) + bc + k % 3] == d)
                return false;
        return true;
    }

    void countPlain(Array<int> &grid, const int from, int &count)
    {
        int cell = from;

        while (cell < 81 && grid[cell] != 0)
            cell++;
        if (cell == 81) {
            count++;
            return;
        }
        for (int d = 1; d <= 9 && count < 2; d++)
            if (fits(grid, cell, d)) {
                grid[cell] = d;
                countPlain(grid, cell + 1, count);
                grid[cell] = 0;
            }
    }

    bool fill(Array<int> &grid, const int cell, std::mt19937 &rng) // a random full grid
    {
        int order[9] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };

        if (cell == 81)
            return true;
        std::shuffle(order, order + 9, rng);
        for (const int d : order)
            if (fits(grid, cell, d)) {
                grid[cell] = d;
                if (fill(grid, cell + 1, rng))
                    return true;
                grid[cell] = 0;
            }
        return false;
    }

    void testSudokuAgainstBacktracking()
    {
        std::mt19937 rng{ 20261222u };
        int tried = 0, agreed = 0, mix[3] = { 0, 0, 0 };

        for (int t = 0; t < 1500; t++) {
            Array<int> grid(81, 0);
            fill(grid, 0, rng);
            const int clues = 30 + static_cast<int>(rng() % 30);
            Array<int> order{ };
            for (int c = 0; c < 81; c++)
                order.push_back(c);
            std::shuffle(order.begin(), order.end(), rng);
            for (int k = clues; k < 81; k++)
                grid[order[k]] = 0;
            if (t % 3 == 0) // change a clue to a digit no clue of its row, column or box has: often no solution then
                for (int k = 0; k < clues; k++) {
                    const int cell = order[k], old = grid[cell];
                    grid[cell] = 0;
                    const int d = 1 + static_cast<int>(rng() % 9);
                    if (d != old && fits(grid, cell, d)) {
                        grid[cell] = d;
                        break;
                    }
                    grid[cell] = old;
                }

            Array<int> work = grid;
            int count = 0;
            countPlain(work, 0, count);
            const Sudoku::Verdict expected = (count == 0 ? Sudoku::Verdict::none : count == 1 ? Sudoku::Verdict::unique : Sudoku::Verdict::multiple);
            const Sudoku::Result result = Sudoku{ grid }.solve();
            bool ok = (result.verdict == expected && result.solutions.size() == static_cast<std::size_t>(count));
            for (const Array<int> &solution : result.solutions)
                ok = ok && solves(solution, grid);
            if (ok && result.solutions.size() == 2)
                ok = (result.solutions[0] != result.solutions[1]);
            tried++;
            agreed += ok ? 1 : 0;
            mix[static_cast<int>(expected)]++;
            if (!ok)
                check(false, "the sudoku search disagrees with plain backtracking on " + digits(grid));
        }
        std::printf("sudoku: %d random puzzles with 30 to 59 clues (%d with one solution, %d with more, %d with none), %d agree\n",
                    tried, mix[0], mix[1], mix[2], agreed);
        check(tried == agreed, "every random sudoku agrees");
    }
}

int main()
{
    testNonogramFiles();
    testFifteenFiles();
    testShow();
    testHeap();
    testFileNames();
    testVerdicts();
    testAgainstBruteForce();
    testSudokuFiles();
    testSudokuVerdicts();
    testSudokuAgainstBacktracking();
    std::printf("puzzle_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
