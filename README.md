# cxxs

Dev-C++ `-std=c++17 -O3`

## Building on Windows

Open `src/cxxs.dev` in [Embarcadero Dev-C++ 6.3](https://github.com/Embarcadero/Dev-Cpp/releases), which comes with TDM-GCC 9.2.0, and build. The code needs C++17, so older Dev-C++ versions will not do:

- The original Dev-C++ 4.9.9.2, which SourceForge's `dev-cpp` project still hands out, has GCC 3.4.2. On current Windows its `g++.exe` may crash before compiling anything (`make.exe: *** [fifteenpuzzle.o] Error -1073741674`), and GCC 3.4.2 predates C++11 anyway.
- Orwell Dev-C++ 5.11 has TDM-GCC 4.9.2, which does not take `-std=c++17`.

A project of your own needs every file of `src/`, `cscratch.c` included: it defines `os` and the helpers the rest of the code calls, and without it the link fails with `undefined reference to 'int2size_t'`. The other backends, `cscratch_posix.c` and `cscratch_board.c`, compile to nothing on Windows. Put `-std=c++17` and `-O3` in Project Options › Parameters › C++ compiler. The C compiler box goes only to files compiled as C, and `src/cxxs.dev` compiles every file as C++, `.c` files too.

## Nonogram Solver

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)
#4 Try the console line editor
#5 Solve sudoku
#6 Try the LCD printer
#7 Solve pentomino

Enter the number of the menu: 1
Enter the file name of the Nonogram puzzle: ../etc/nonogrampuzzle1.txt

..######..
.##....##.
.##....##.
.......##.
.......##.
....####..
....##....
..........
....##....
....##....


Press any key...
```

### Puzzle files

`etc/nonogrampuzzle1.txt`, the puzzle above, looks like this:

```
rows
6
2 2
...
cols
0
2
...
end
```

After `rows` comes one line for each row, from the top, and after `cols` one line for each column, from the left. A line lists the lengths of its blocks of black cells in order, separated by spaces; `0` stands for a line with no black cells. Blank lines are skipped, and lines before `rows` or after `end` are ignored, so a file can start with a title. Spaces at the ends of a line, Windows line ends and a UTF-8 byte order mark make no difference.

A mistake stops the solver at the line it is on:

```
Enter the file name of the Nonogram puzzle: heart.txt
***Nonogram::scanPuzzle(): line 7: "2,2" is not a block length...
Abort...
```

The solver also checks that each clue fits in its line, and that the row clues and the column clues add up to the same number of black cells.

A file name may contain spaces, and quotes around it are dropped, so a path copied with Windows' "Copy as path", or a file dragged into the console window, can be used as it is. The same goes for the 15-puzzle.

### Fast mode

Menu `#3` reads the same files as `#1`, but decides each row and column by dynamic programming instead of trying every placement of its clue. A line then takes O(length × blocks) time: on a 40×40 test puzzle, `#1` takes about 30 seconds and `#3` well under a tenth of a second.

Both modes start with line logic: they solve the rows and columns again and again until nothing changes. That decides only the cells that every solution shares, so it can stop with cells left open. `#1` then prints `cannot solve the puzzle by line logic alone (the fast mode searches further)...`, but `#3` goes on:

1. It tries each open cell black and then white, solving lines after each try. A value that leads to a contradiction is impossible, so the cell gets the other one; a cell that both tries decide the same way gets that value. This repeats until a whole round decides nothing.
2. Then it guesses the cell whose two tries decided the most cells, and goes back to step 1. When a guess runs into a contradiction, it is undone and the cell's other value is tried.

This visits every solution, so `#3` always ends with one of: the only solution, followed by `This is the only solution.`; two different solutions, after `The puzzle has more than one solution. Two of them:`; or `the puzzle has no solution...`. In `etc/nonogrampuzzle2.txt`, line logic alone leaves 28 cells open:

```
Enter the number of the menu: 3
Enter the file name of the Nonogram puzzle: ../etc/nonogrampuzzle2.txt

...#...#...#....
..#...#...#.....
...#...#...#....
................
.#############..
.#...........###
.#...........#.#
.#...........#.#
.#...........###
.#...........#..
..#.........#...
...#########....
#..............#
.##############.

This is the only solution. Line logic alone left 28 cells open.

Press any key...
```

An unlucky early guess can keep a search busy for a long time. So if the search has not finished after 1000 guesses, a second one joins in and the two take turns: the second breaks ties between cells at random and keeps starting over with short runs, so no single guess holds it up for long. The answer comes from whichever finishes first.

Puzzles drawn as pictures rarely need many guesses: 300 random picture-like puzzles of 10 to 40 cells a side took about a second in all. Random dot patterns are the hard case: of 559 of them, 13 to 30 cells a side, 540 took under a second and all but 7 under 10 seconds, but the slowest took about a minute, and larger ones can take much longer.

## 15-puzzle

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)
#4 Try the console line editor
#5 Solve sudoku
#6 Try the LCD printer
#7 Solve pentomino

Enter the number of the menu: 2
Enter the file name of the 15-puzzle: ../etc/fifteenpuzzle1.txt

13  1  _  4
 2  9  5 11
14  8 12  3
 7 15  6 10

Searching for a shortest solution...
Solved in 42 moves. Slide these tiles into the blank, in order:
4 11 3 12 8 9 2 13 1 2 9 15 7 14 13
9 5 3 11 4 3 8 6 7 15 6 7 10 12 11
8 7 10 15 14 13 9 5 6 10 11 12

Press any key...
```

A puzzle file lists the 16 cells row by row, with `0` for the blank. The goal is `1` to `15` in order with the blank in the bottom-right corner. As with nonograms, blank lines, spaces and a byte order mark make no difference, and a mistake is reported with its line.

The solver first checks solvability (half of all arrangements can never reach the goal) and then runs IDA* with additive pattern databases: the tiles are split into three groups of five, and for each group a table gives the fewest moves of that group's own tiles needed to bring them home. The sum of the three is a lower bound on the moves left, so the move list printed is a shortest one. The same bound is also taken for the board mirrored across its main diagonal, and the larger of the two is used.

Each run builds the three tables first, which takes about a second and 25 MB of memory. Typical random puzzles are then solved in under a second; the hardest positions, which need 80 moves, take a few minutes.

## Sudoku

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)
#4 Try the console line editor
#5 Solve sudoku
#6 Try the LCD printer
#7 Solve pentomino

Enter the number of the menu: 5
Enter the file name of the sudoku: ../etc/sudoku2.txt

4 . . | 5 7 . | . . .
. . . | . 4 1 | . . .
2 . . | . . . | . . .
------+-------+------
. 2 . | 8 . . | . . .
. . 3 | . . . | 5 . 8
. 5 . | . . 3 | . 1 7
------+-------+------
. . 6 | . . 9 | 4 . 3
. . . | . 1 . | 9 . .
7 . . | . . 8 | . . .

4 6 1 | 5 7 2 | 8 3 9
3 8 5 | 9 4 1 | 7 6 2
2 7 9 | 3 8 6 | 1 4 5
------+-------+------
1 2 7 | 8 6 5 | 3 9 4
6 4 3 | 1 9 7 | 5 2 8
9 5 8 | 4 2 3 | 6 1 7
------+-------+------
8 1 6 | 2 5 9 | 4 7 3
5 3 2 | 7 1 4 | 9 8 6
7 9 4 | 6 3 8 | 2 5 1

This is the only solution. Singles alone left 53 cells open; the search made 46 guesses.

Press any key...
```

A puzzle file has the 81 cells row by row: a digit for a clue, and `.` or `0` for an empty cell. Spaces, tabs and the characters `|`, `-` and `+` are skipped, so the cells can be on nine lines with the boxes drawn, as the solver prints them (`etc/sudoku1.txt`), or all on one line (`etc/sudoku2.txt`). A line that starts with `#` is a comment. A mistake is reported with its line, and so is a digit that appears twice in a row, column or box.

The solver first fills in what the rules force: a cell with one digit left (a naked single), and a digit with one cell left in its row, column or box (a hidden single). When that stops, it takes the open cell with the fewest digits left, tries each of them, and backtracks on a contradiction. Like the nonogram search, it stops at the second solution, so it ends with the only solution, two different solutions after `The puzzle has more than one solution. Two of them:`, or `the puzzle has no solution...`.

The solver is in `src/sudoku.cpp`; a Dev-C++ project needs that file added to build.

A puzzle takes well under a millisecond: more than 7000 random puzzles, from 8 to 51 clues, with and without a solution, took at most 0.8 ms each. The slowest case known here is a puzzle whose 17 clues leave the bottom two rows empty: it has many solutions, but the search needs about 650,000 guesses, 0.4 seconds, to find the first one.

## Pentominoes

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)
#4 Try the console line editor
#5 Solve sudoku
#6 Try the LCD printer
#7 Solve pentomino

Enter the number of the menu: 7
Enter the file name of the pentomino board: ../etc/pentomino2.txt

. . . . . . . .
. . . . . . . .
. . . . . . . .
. . . * * . . .
. . . * * . . .
. . . . . . . .
. . . . . . . .
. . . . . . . .

Searching for every solution...
The puzzle has 65 solutions, or 520 with their rotations and reflections.
The first one found:

F F Y Y Y Y Z V
I F F Y Z Z Z V
I F W W Z V V V
I W W * * U U U
I W T * * U X U
I P T T T X X X
P P T N N N X L
P P N N L L L L

The search placed a piece 116769 times.

Press any key...
```

A pentomino is a piece of five squares joined edge to edge. There are 12 of them, named after the letters they look like: F, I, L, N, P, T, U, V, W, X, Y and Z. The puzzle is to cover a board with them. A piece can be rotated and turned over, and is used at most once.

A puzzle file has the board row by row: `.` for a cell to fill and `*` for a hole, as many in every row. Spaces, tabs and blank lines are skipped, and a line that starts with `#` is a comment. The board has 5, 10, ... or 60 cells to fill: 60 take all 12 pieces, and fewer leave some out. To give the puzzle a start, write the letter of a piece in a cell that this piece must cover. `etc/pentomino3.txt` is a 6 x 10 board with three letters, and only one solution is left. A mistake is reported, with its line if it is in one.

The solver finds every solution. It counts them in two ways: with those that a rotation or a reflection of the board turns into each other as one solution, and all of them. The counts agree with the published ones: 2339 solutions for 6 x 10 (`etc/pentomino1.txt`), 1010 for 5 x 12, 368 for 4 x 15, 2 for 3 x 20 and 65 for a chessboard without its centre (`etc/pentomino2.txt`).

Filling a board is an exact cover problem: of all the ways to put a piece on the board, choose some that cover each cell once and use each piece at most once. `src/exactcover.hpp` solves any problem of this kind, by Knuth's Algorithm X with dancing links. It takes the cell or piece with the fewest ways left, tries each of them, and takes a choice back by putting a few links back where they were. It knows nothing of pentominoes, and the tests also use it for the n queens and as a second sudoku solver:

```cpp
ExactCover problem{ 4, 1 };     // items 0 to 3 must be covered once, and item 4 at most once
problem.addOption({ 0, 1, 4 }); // option 0
problem.addOption({ 2, 3, 4 }); // option 1, which cannot go with option 0: item 4
problem.addOption({ 2, 3 });    // option 2
problem.solve([](const Array<int> &options) {
    // called for each solution: here only once, with options 0 and 2 in some order
    return true;                // false would stop the search
});
```

Each search works on a copy of the links and leaves the problem as it was, however it ends. So the function may also throw, or solve, copy or extend the problem it is given a solution of.

A rotation or a reflection that leaves the board as it is turns each solution into another one, so it is enough to search for one of them. For that, the first piece that a solution uses gets only one of the places that are turned into each other. On a rectangle this cuts the time to about a third.

A 6 x 10 board takes about 2 seconds at 2.3 GHz. The slowest board found so far, 7 x 8 without a corner, has 37324 solutions and takes about 12.

The solver is in `src/pentomino.cpp`, and `src/cxxs.dev` has it and `src/exactcover.hpp`.

## LCD printer

`src/pprinters.hpp` lays text out on a character display, such as the 16x2 I2C LCD of [MeCapstone](https://github.com/KiJeong-Lim/MeCapstone), whose `LcdPrinter` it comes from. As there, `print()` adds to an item, `println()` ends it, each item starts in the next section of the screen, and the frame goes to the display when the printer is destroyed. Menu `#6` draws MeCapstone's screens on LCDs made of text:

```
Enter the number of the menu: 6
sout> A 16x2 LCD in two sections a row, as in MeCapstone:
+----------------+
|> SYSTEM ONLINE |
|VERSION = 2.00  |
+----------------+
sout> (32 characters sent to the display)
sout> A message too long for a section wraps at spaces:
+----------------+
|ALL CELLS ARE   |
|RECOGNIZED      |
+----------------+
sout> (28 characters sent to the display)
sout> Five items need three rows, so they come in pages, a second each.
sout> -12.3456, printed with 3 decimals, keeps 2 to fit in its section:
+----------------+
|B1=3.81  75.00% |
|B2=3.79  100.00%|
+----------------+
sout> (31 characters sent to the display)
+----------------+
|I=-12.35        |
|                |
+----------------+
sout> (28 characters sent to the display)
+----------------+
|B1=3.81  75.00% |
|B2=3.79  100.00%|
+----------------+
sout> (28 characters sent to the display)
sout> B1 goes from 3.81 to 3.82 within the second: one cell changes.
+----------------+
|B1=3.82  75.00% |
|B2=3.79  100.00%|
+----------------+
sout> (1 character sent to the display)
sout> The same screen on a 20x4 LCD: one page, every decimal.
+--------------------+
|B1=3.82    75.00%   |
|B2=3.79    100.00%  |
|I=-12.346           |
|                    |
+--------------------+
sout> (80 characters sent to the display)

Press any key...
```

Where MeCapstone's version had its layout fixed at compile time and cut what did not fit, this one adapts:

- The sections follow from the display, whatever its width and height, and from how many sections a row should have (16 columns in 2 sections are 8 + 8; 20 columns in 3 are 6 + 7 + 7).
- An item too long for its section takes the next sections of the row. One too long for the rest of the row starts a row of its own, and wraps at spaces (`"ALL CELLS ARE RECOGNIZED"` no longer has to be cut by hand into `"ALL CELL"`, `"S ARE RE"`, `"COGNIZED"`).
- A number never loses digits: it gives up decimals until it fits its section, and if even that is not enough, it keeps every decimal and takes more sections.
- What does not fit on the screen comes in pages. A page stays up for a while (2 seconds unless set otherwise); after that, each new frame shows the next page.
- Only the cells that changed are sent, and the display is never cleared, so it does not flicker, and a slow I2C LCD gets as few bytes as possible.

The display is a template argument: any type with its size as `static constexpr int COLUMNS, ROWS` and a `put()` that shows text at a row and column. The buffers then have the display's own size, fixed at compile time, and `put()` is a plain call that the compiler can inline. If `put()` finds that the display has lost what it showed, it can start the display again and call the screen's `redraw()`: the next frame is then sent whole. With the LiquidCrystal_I2C library MeCapstone used:

```cpp
struct I2cLcd {
    static constexpr int COLUMNS = 16, ROWS = 2;
    LiquidCrystal_I2C &lcd;
    void put(int row, int column, const char *text, int size)
    {
        lcd.setCursor(column, row);
        for (int i = 0; i < size; i++)
            lcd.write(text[i]);
    }
};

I2cLcd display{ lcd };
LcdScreen<I2cLcd> screen{ display };   // 2 sections a row, 2 seconds a page

void showCharging()
{
    LcdPrinter<I2cLcd> lcd{ screen };   // a frame of two screenfuls; LcdPrinter<I2cLcd, 6> for 6 rows
    lcd.print("B1=");
    lcd.println(cellV[0]);              // "B1=3.80"
    // ...
}
```

A type that is not a display gets one error, `a display needs static COLUMNS and ROWS, and put(int row, int column, const char *text, int size)`, rather than pages of template errors.

A template is compiled again for each display it is used with, so only what is small or depends on the display is in one: `LcdScreen`, which calls `put()`, and a thin `LcdPrinter`, which holds the buffers. The printing and the layout are in its base class `LcdPrinterBase`, and the number formats in `LcdFormat`, compiled once for every display. Code that prints can do the same by taking an `LcdPrinterBase &`:

```cpp
void printCharging(LcdPrinterBase &lcd)   // one copy, for the 16x2 LCD and any other
{
    lcd.print("B1=");
    lcd.println(cellV[0]);
    // ...
}
```

For an Arduino Uno (avr-gcc 7.3, `-Os`), a program that shows MeCapstone's charging screen on a 16x2 LCD takes 6,392 bytes of flash, nearly all of it the printer and the floating-point and 64-bit arithmetic its number formats need; a second display type of another size adds 1,058 bytes. An `LcdPrinter<I2cLcd>` takes 189 bytes of stack, its buffers included, and an `LcdScreen<I2cLcd>` 49 bytes.

The printer is all in the header and needs nothing but `os.millis()` from the hardware layer (`ConsoleLcd`, the display of menu `#6`, also uses `os.write()`). It uses no heap and only C headers, and builds with avr-gcc for an Arduino Uno.

## Console IO

`IO`, a one-line editor, and `SerialPrinter`, which writes tagged log lines, were written for the serial console of an embedded board. They run on the PC through the same small hardware layer, and menu `#4` tries the editor. Below, `hello` was typed, then Left, Left, Delete, `X` and Enter, then Esc:

```
Enter the number of the menu: 4
sout> Type a line and press Enter; Esc leaves.
helXo
sout> echo: helXo
sout> Leaving the prompt...

Press any key...
```

Typing inserts at the caret; Left, Right, Home and End move it; Backspace and Delete erase one character, a multi-byte one (such as a Hangul syllable) as a whole; Enter submits the line and Esc or Ctrl+C cancels it. A line holds 63 bytes. `IO::runPrompt()` handles at most one key per call and never waits for input, so a board's main loop can call it between other work.

### Hardware layer

Everything the program needs from the machine is in `struct OS_C_API` in `src/cscratch.h`: reading input bytes without waiting (`kbhit`, `getch`), writing output (`write`), a millisecond clock, and how the console sends keys and text. Exactly one backend provides it:

| Backend | File | Built when | Special keys | Text |
|---|---|---|---|---|
| Windows console | `src/cscratch.c` | `_WIN32` | conio: 0x00 or 0xE0, then a code | console code page (949, 65001 for UTF-8, ...) |
| Linux/macOS terminal | `src/cscratch_posix.c` | `__unix__` or `__APPLE__` | VT100: `ESC [ D`, `ESC [ 3 ~`, ... | UTF-8 |
| Board | `src/cscratch_board.c` | `SCRATCH_BOARD` | VT100, as a serial terminal sends them | UTF-8 |

The other backend files compile to nothing, so a project can simply include all of `src/`, as `src/cxxs.dev` does.

### Putting it on a board

1. Add `src/io.hpp`, `src/io.cpp`, `src/pprinters.hpp`, `src/cscratch.h`, `src/cscratch.c` and `src/cscratch_board.c` to the board's project and define `SCRATCH_BOARD`.
2. Provide these five functions in the board's code (declare them `extern "C"` in a C++ file):

   ```c
   int board_console_readable(void);                          /* nonzero if a received byte is waiting */
   int board_console_getc(void);                              /* the next received byte */
   void board_console_write(const char *bytes, size_t count); /* send bytes */
   void board_delay_ms(unsigned long int ms);
   unsigned long int board_millis(void);                      /* milliseconds since start */
   ```

3. Call `runPrompt()` of an `IO` from the main loop, and log with `scratch::sout << ...`.

The board backend ends lines with `"\r\n"` and pauses 5 ms after each `SerialPrinter` line (`line_delay_ms` in `src/cscratch_board.c`; 0 turns it off). The IO layer uses no iostreams and takes about 5 KB of code on a Cortex-M4. `SerialPrinter` prints a `double` with `snprintf`, so with newlib-nano (`--specs=nano.specs`) link with `-u _printf_float`, or doubles come out empty. The puzzle solvers read files with iostreams and are meant for the PC.

### Tests and other builds

`make test` builds and runs the host tests: `tests/io_test` checks key decoding, the editor against a model over thousands of random editing sessions, what it leaves on the screen, and `SerialPrinter`, all on a scripted console; `tests/console_test` runs the Windows backend on a model of a Windows console, and checks the bytes that each kind of key gives, Hangul typed with an input method in code pages 949 and 65001, and that Ctrl+C cancels the line and does not end the program; `tests/lcd_test` checks the LCD printer's layout, numbers, pages and the cells it sends, on a recording display; `tests/board_test` runs the board backend with scripted board functions, the LCD printer included; `tests/puzzle_test` checks what the puzzle readers accept and the message for each mistake, the file name prompt, and the nonogram and sudoku verdicts, comparing the nonogram search with a brute-force count of the solutions of 4000 small random puzzles and the sudoku search with plain backtracking on 1500 random puzzles; `tests/cover_test` checks the exact cover engine against a search over every set of options on 3000 random problems and against the sudoku solver, that a problem stays as it was after a search that ends in an exception or runs out of memory, and the pentomino solver against published counts and against a plain search on 2000 random boards, many of them symmetric or with letters given. `make` builds the whole program for a Linux or macOS terminal as `build/cxxs`.
