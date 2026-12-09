# Gomoku

A local 19×19 Gomoku game.

## Build and play

Use a C++20 compiler, Make, pkg-config, and the Qt 6 Widgets development package. The headless UI tests also use Qt 6 Test.

```sh
make
./Gomoku
make test
make benchmark
make format
make lint
```

`make format` runs clang-format in place on C++ sources and headers. `make lint` runs clang-tidy on the application and tests using the same Qt include flags as the build.

The game opens in human vs. computer mode. Use **New game** to choose two players, an opening, or custom rules. Place stones by clicking an intersection or by using the arrow keys and Enter. In two-player mode, **Suggest move** marks a legal move for the current player. The AI timer updates during the search and shows the elapsed time afterward. **Search details** shows the completed depth, nodes, evaluation, and principal variation.

## Code layout

- `src/core/` holds the board, move rules and undo, and the match session with openings, clocks, and replay.
- `src/ai/` evaluates positions, searches for moves, and chooses actions for the current session phase.
- `src/ui/` contains the Qt window, the board widget, and the New Game dialog.
- `src/persistence/` reads and writes `.gomoku` records.
- `tests/` covers the core and AI without Qt, with a separate Qt suite for records and gameplay.

## Rules for the project

- A placement can capture several bracketed pairs at once. A stone placed between two enemy endpoints stays on the board until the opponent actually makes a capturing move.
- A player wins with ten captured stones or an unanswerable line of five or more. A line is provisional if one reply can capture enough stones to win or remove every qualifying line. The defender gets one turn to do so.
- A free-three is a straight or broken three that can become four in a row with two open ends. A move that creates more than one free-three is forbidden unless it also captures a pair.

## AI and peer evaluation

Negamax is minimax expressed from the current player's perspective. It scores each reply from the other player's perspective and negates that score. Alpha-beta pruning skips branches when a previously examined choice already makes them irrelevant. Iterative deepening completes progressively deeper searches so a deadline can return the best result of the last completed pass.

The engine maintains line bitmasks, neighborhood counts, and a hash as stones are placed and removed. A fixed-size transposition table reuses results from positions reached by different move orders. The evaluation favors open fours, broken fours, open threes, captures, and moves that threaten vulnerable pairs. Move ordering puts immediate wins and defenses first and limits lower-priority quiet moves to keep depth 10 practical. Search can continue without a transposition table if its allocation fails.

Run `make benchmark` for a deterministic suite of opening, midgame, and endgame positions. It checks tactical moves, verifies that the mean stays below 500 ms, and checks that depth 10 is completed on multiple positions in the test set. A search can finish before depth 10 when it reaches a decisive result earlier. It can also stop at a shallower completed depth when it hits the time budget. The debug panel shows the actual completed depth in either case.

## Bonuses

1. **Custom rules** lets you toggle captures, endgame captures, and the double-three restriction.
2. **Opening protocols** include Standard, Pro, Swap, and Swap2. In Pro, Black starts at the center, White can use any empty intersection, and Black's second stone goes outside the central 5×5. Swap and Swap2 use seat-based color choice. The project rules apply once ordinary play starts. [Pro and Swap rules](https://www.flyordie.com/gomoku/rules) · [RIF Swap2 rules](https://gomoku.renju.net/gomokurules/)
3. **Save game**, **Open game**, and **Replay** support resuming or inspecting local games. Replay steps through the recorded game without changing the live position.
4. **Match clocks** offer untimed play, five minutes per player, and ten minutes plus five seconds per completed turn. Clocks follow seats through color changes.
5. **AI vs. AI** opens a spectator game with **Play**, **Pause**, and **Step** controls.
