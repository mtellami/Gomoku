# Gomoku and N-puzzle

Two learning projects about search algorithms. Gomoku explores how to choose a move when an opponent can respond. N-puzzle explores how to find a shortest path to a known goal.

## Gomoku

A C++ desktop game with a Qt interface. Players take turns placing stones on a 19×19 board and can capture pairs of opposing stones. The computer uses negamax, a form of minimax, to look ahead at both players' choices. Alpha-beta pruning skips branches that cannot change the decision, and iterative deepening lets the computer keep its best move so far as it searches deeper.

[Explore Gomoku](gomoku/README.md)

## N-puzzle

A Python solver for sliding-tile puzzles. It checks whether a board can reach the clockwise spiral goal, then uses A* to find a shortest sequence of moves. Manhattan distance, misplaced tiles, and linear conflict provide different estimates of how many moves remain. The solver reports how many states it examines and retains so you can compare the heuristics on the same puzzle.

[Explore N-puzzle](n-puzzle/README.md)
