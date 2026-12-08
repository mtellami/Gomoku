# N-puzzle

The solver slides numbered tiles into the clockwise snail goal. A move swaps the blank, represented by `0`, with an orthogonally adjacent tile. Each move costs one.

## Build and run

Use Python 3.10 or later and Make. Run `make` to build `./npuzzle`, `make test` to run the tests, or `make re` to rebuild.

```sh
./npuzzle random 3 --seed 42
./npuzzle random 4 --scramble 12 --seed 42 --heuristic linear-conflict
./npuzzle random 5 --scramble 6 --seed 42
./npuzzle random 17 --scramble 6 --seed 42
```

`random` starts at the goal and makes 20 legal moves by default. Use `--scramble 0` to inspect the goal. A scramble can have a shorter solution than the number of moves used to generate it.

```sh
python3 assets/npuzzle-gen.py 3 --solvable --iterations 30 > board.txt
./npuzzle solve board.txt --heuristic misplaced
./npuzzle solve board.txt --search uniform-cost
./npuzzle solve board.txt --search greedy
```

A board file starts with its width, followed by that many rows of space-separated integers. The minimum width is 3. Every tile from `0` through `N²−1` must appear once. Blank lines and text following `#` are ignored. Exit status is `0` for a solution, `1` for an unsolvable board, and `2` for invalid input or arguments.

## Search and heuristics

The default A* search uses a min-heap ordered by moves made plus the estimated moves remaining. It breaks ties by the lower estimate, then insertion order. A dictionary keyed by immutable board tuples keeps each state's best known cost and predecessor. A better route queues the state again and leaves any older heap entry to be skipped. When the goal is selected, the predecessor chain gives the solution. Uniform-cost search orders by moves made and also finds a shortest path. Greedy search orders by the estimate alone and can return a longer solution.

- **Manhattan** adds each numbered tile's row and column distances to its goal. A move can reduce that sum by at most one.
- **Misplaced** counts numbered tiles outside their goal cells. Each such tile must move at least once.
- **Linear conflict** adds to Manhattan. Of the tiles already in their goal row, those that stay in the row must retain their relative order. The longest increasing subsequence of goal columns bounds how many may stay. Every remaining tile must leave and return, costing two vertical moves beyond Manhattan. Columns use the same argument for horizontal moves.

The solvability check compares the parity of the full permutation relative to the snail goal with the parity of the blank's distance from its goal cell. A single swap flips the permutation parity and moves the blank to the opposite checkerboard color. Their parity relationship identifies the two reachability classes of the square sliding puzzle.

## Code structure

`npuzzle.py` launches the program. In `src/`, `cli.py` reads and validates input and prints results, `board.py` defines legal moves and the snail goal, `heuristics.py` estimates the distance to the goal, and `search.py` explores states and reconstructs the solution.

## Reading the results

In an interactive terminal, the solver animates the solution in place, shows the empty tile as a blank cell, and leaves the goal board visible beneath the search stats. Redirected output and terminals too small to fit the board list every board with `0` for the empty tile.

**States selected** counts each valid selection from the open set, including the goal and any state selected again after reopening. **Peak states in memory** counts distinct discovered boards retained in the dictionary. The heap can hold multiple references to the same board. **Moves** counts transitions between the printed boards, which include the start and goal. Search time and memory depend on the scramble, so shallow scrambles make practical demonstrations for larger boards.
