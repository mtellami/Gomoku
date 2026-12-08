"""Solve sliding puzzles with a clockwise snail goal."""

import argparse
from collections.abc import Iterable

from .board import Board, Puzzle
from .heuristics import HEURISTICS
from .search import SEARCH_PRIORITIES, SearchResult, search


def parse_board(lines: Iterable[str]) -> tuple[int, Board]:
    content = (line.partition("#")[0].split() for line in lines)
    rows = (tokens for tokens in content if tokens)
    header = next(rows, [])
    if len(header) != 1 or not _is_decimal(header[0]):
        raise ValueError("expected a single integer board size")
    size = int(header[0])
    if size < 3:
        raise ValueError("board size must be at least 3")

    tile_count = size * size
    tiles = []
    seen = set()
    row_count = 0
    for row_count, tokens in enumerate(rows, start=1):
        if row_count > size:
            raise ValueError(f"expected exactly {size} board rows")
        if len(tokens) != size:
            raise ValueError(f"row {row_count} must contain {size} tiles")
        for token in tokens:
            if not _is_decimal(token):
                raise ValueError(f"row {row_count} contains an invalid tile {token!r}")
            tile = int(token)
            if tile >= tile_count:
                raise ValueError(f"tile {tile} is outside 0 through {tile_count - 1}")
            if tile in seen:
                raise ValueError(f"duplicate tile {tile}")
            seen.add(tile)
            tiles.append(tile)
    if row_count != size:
        raise ValueError(f"expected exactly {size} board rows")
    return size, tuple(tiles)


def _is_decimal(token: str) -> bool:
    return token.isascii() and token.isdecimal()


def print_result(result: SearchResult, size: int) -> None:
    print(f"States selected: {result.selected}")
    print(f"Peak states in memory: {result.peak_states}")
    print(f"Moves: {len(result.path) - 1}")
    width = len(str(size * size - 1))
    for board in result.path:
        print()
        for offset in range(0, len(board), size):
            print(
                " ".join(f"{tile:{width}d}" for tile in board[offset : offset + size])
            )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    solve = commands.add_parser("solve", help="read a starting board from a file")
    solve.add_argument("file", help="path to a board file")
    generate = commands.add_parser(
        "random", help="generate and solve a scrambled board"
    )
    generate.add_argument("size", type=int, help="board width, at least 3")
    generate.add_argument(
        "--scramble",
        type=int,
        default=20,
        metavar="STEPS",
        help="number of random legal moves from the goal (default: 20)",
    )
    generate.add_argument("--seed", type=int, help="seed for repeatable scrambles")
    for command in (solve, generate):
        command.add_argument(
            "--heuristic",
            choices=HEURISTICS,
            default="manhattan",
            help="heuristic to use (default: manhattan)",
        )
        command.add_argument(
            "--search",
            choices=SEARCH_PRIORITIES,
            default="astar",
            help="search strategy to use (default: astar)",
        )

    args = parser.parse_args()
    if args.command == "solve":
        try:
            with open(args.file, encoding="utf-8") as source:
                size, start = parse_board(source)
        except (OSError, ValueError) as error:
            solve.error(str(error))
        puzzle = Puzzle(size)
    else:
        if args.size < 3:
            generate.error("board size must be at least 3")
        if args.scramble < 0:
            generate.error("--scramble must be nonnegative")
        puzzle = Puzzle(args.size)
        start = puzzle.scramble(args.scramble, args.seed)

    result = search(puzzle, start, args.heuristic, args.search)
    if result is None:
        print("Puzzle is unsolvable.")
        return 1
    print_result(result, puzzle.size)
    return 0
