"""Solve sliding puzzles with a clockwise snail goal."""

import argparse
from collections.abc import Iterable
from itertools import cycle
import os
from shutil import get_terminal_size
import sys
from threading import Event, Thread
from time import sleep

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


def _animate_search(finished: Event) -> None:
    for dots in cycle((".", "..", "...")):
        print(f"\rSolving{dots:<3}", end="", file=sys.stderr, flush=True)
        if finished.wait(0.25):
            return


def _search_with_progress(
    puzzle: Puzzle, start: Board, heuristic: str, strategy: str
) -> SearchResult | None:
    if not sys.stderr.isatty() or os.environ.get("TERM") == "dumb":
        return search(puzzle, start, heuristic, strategy)

    finished = Event()
    animation = Thread(target=_animate_search, args=(finished,), daemon=True)
    animation.start()
    try:
        return search(puzzle, start, heuristic, strategy)
    finally:
        finished.set()
        animation.join()
        print("\r\x1b[2K", end="", file=sys.stderr, flush=True)


def print_result(result: SearchResult, size: int) -> None:
    print(f"States selected: {result.selected}")
    print(f"Peak states in memory: {result.peak_states}")
    print(f"Moves: {len(result.path) - 1}")
    width = len(str(size * size - 1))
    animate = sys.stdout.isatty() and os.environ.get("TERM") != "dumb"
    if animate:
        columns, lines = get_terminal_size()
        animate = size * (width + 1) - 1 <= columns and size < lines

    for step, board in enumerate(result.path):
        frame = "\n".join(
            " ".join(
                ("" if animate and tile == 0 else str(tile)).rjust(width)
                for tile in board[offset : offset + size]
            )
            for offset in range(0, len(board), size)
        )
        prefix = "\n"
        if animate and step > 0:
            sleep(0.2)
            # Return to the first row and overwrite the equally sized board.
            prefix = f"\x1b[{size}F"
        print(prefix + frame, flush=animate)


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

    result = _search_with_progress(puzzle, start, args.heuristic, args.search)
    if result is None:
        print("Puzzle is unsolvable.")
        return 1
    print_result(result, puzzle.size)
    return 0
