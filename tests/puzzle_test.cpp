// Host tests of the puzzle files, the file name prompt and the nonogram search. Run with
// `make test`.
//   - nonogram and 15-puzzle files: what the parsers accept (byte order marks, Windows
//     line ends, spaces, blank lines) and the message, with its line, for each mistake;
//   - scratch::askFileName(): spaces and quotes;
//   - the nonogram verdicts (unique, more than one, none, and classic mode's "cannot
//     solve") and the text the menu prints for each;
//   - the search against a brute-force count of the solutions of thousands of small
//     random puzzles, some with clues swapped so that they have no solution.

#include "scratch.hpp"

#include <cstdio>
#include <random>

namespace
{
    typedef Nonogram::Solver Solver;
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
}

int main()
{
    testNonogramFiles();
    testFifteenFiles();
    testFileNames();
    testVerdicts();
    testAgainstBruteForce();
    std::printf("puzzle_test: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
