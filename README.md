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

Press any key...
```
