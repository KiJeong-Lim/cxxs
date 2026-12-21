# cxxs

Dev-C++ `-std=c++17 -O3`

## Nonogram Solver

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)
#4 Try the console line editor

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

### Fast mode

Menu `#3` reads the same puzzle files and prints the same result as `#1`, but decides each row and column by dynamic programming instead of trying every placement of its clue. A line then takes O(length × blocks) time: on a 40×40 test puzzle, `#1` takes about 30 seconds and `#3` well under a tenth of a second.

Both modes use line logic only, so a puzzle that needs guessing prints `cannot solve the puzzle...` in either mode.

## 15-puzzle

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)
#4 Try the console line editor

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

A puzzle file lists the 16 cells row by row, with `0` for the blank. The goal is `1` to `15` in order with the blank in the bottom-right corner.

The solver first checks solvability (half of all arrangements can never reach the goal) and then runs IDA* with additive pattern databases: the tiles are split into three groups of five, and for each group a table gives the fewest moves of that group's own tiles needed to bring them home. The sum of the three is a lower bound on the moves left, so the move list printed is a shortest one. The same bound is also taken for the board mirrored across its main diagonal, and the larger of the two is used.

Each run builds the three tables first, which takes about a second and 25 MB of memory. Typical random puzzles are then solved in under a second; the hardest positions, which need 80 moves, take a few minutes.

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
| Windows console | `src/cscratch.c` | `_WIN32` | conio: 0x00 or 0xE0, then a code | console code page (949, ...) |
| Linux/macOS terminal | `src/cscratch_posix.c` | `__unix__` or `__APPLE__` | VT100: `ESC [ D`, `ESC [ 3 ~`, ... | UTF-8 |
| Board | `src/cscratch_board.c` | `SCRATCH_BOARD` | VT100, as a serial terminal sends them | UTF-8 |

The other backend files compile to nothing, so a project can simply include all of `src/`. The Dev-C++ project needs no new files.

### Putting it on a board

1. Add `src/io.hpp`, `src/io.cpp`, `src/cscratch.h`, `src/cscratch.c` and `src/cscratch_board.c` to the board's project and define `SCRATCH_BOARD`.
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

`make test` builds and runs the host tests: `tests/io_test` checks key decoding, the editor against a model over thousands of random editing sessions, what it leaves on the screen, and `SerialPrinter`, all on a scripted console; `tests/board_test` runs the board backend with scripted board functions. `make` builds the whole program for a Linux or macOS terminal as `build/cxxs`.
