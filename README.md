# cxxs

Dev-C++ `-std=c++17 -O3`

## Nonogram Solver

```
<><> Project: scratch <><><><><><><>

[Menu]

#1 Solve nonogram
#2 Solve 15-puzzle
#3 Solve nonogram (fast mode)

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
