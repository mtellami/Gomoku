#!/usr/bin/env python3
"""Solve sliding puzzles with a clockwise snail goal."""

from __future__ import annotations

import argparse
from bisect import bisect_left
from dataclasses import dataclass
from heapq import heappop, heappush
from itertools import count
import random
import sys
from typing import Iterable


Board = tuple[int, ...]
HEURISTICS = ("manhattan", "misplaced", "linear-conflict")
SEARCH_MODES = ("astar", "uniform-cost", "greedy")


def parse_board(lines: Iterable[str]) -> tuple[int, Board]:
    content = (line.partition("#")[0].split() for line in lines)
    rows = (tokens for tokens in content if tokens)
    header = next(rows, [])
    if len(header) != 1 or not is_decimal(header[0]):
        raise ValueError("expected a single integer board size")
    size = int(header[0])
    if size < 3:
        raise ValueError("board size must be at least 3")

    tiles = []
    seen = set()
    row_count = 0
    for row_count, tokens in enumerate(rows, start=1):
        if row_count > size:
            raise ValueError(f"expected exactly {size} board rows")
        if len(tokens) != size:
            raise ValueError(f"row {row_count} must contain {size} tiles")
        for token in tokens:
            if not is_decimal(token):
                raise ValueError(f"row {row_count} contains an invalid tile {token!r}")
            tile = int(token)
            if tile >= size * size:
                raise ValueError(f"tile {tile} is outside 0 through {size * size - 1}")
            if tile in seen:
                raise ValueError(f"duplicate tile {tile}")
            seen.add(tile)
            tiles.append(tile)
    if row_count != size:
        raise ValueError(f"expected exactly {size} board rows")
    return size, tuple(tiles)


def is_decimal(token: str) -> bool:
    return token.isascii() and token.isdecimal()


def snail_goal(size: int) -> Board:
    positions = []
    for start in range((size + 1) // 2):
        end = size - 1 - start
        positions.extend(start * size + column for column in range(start, end + 1))
        positions.extend(row * size + end for row in range(start + 1, end + 1))
        if start < end:
            positions.extend(end * size + column for column in range(end - 1, start - 1, -1))
            positions.extend(row * size + start for row in range(end - 1, start, -1))
    board = [0] * (size * size)
    for tile, position in enumerate(positions[:-1], start=1):
        board[position] = tile
    return tuple(board)


def neighbor_indices(size: int, position: int) -> tuple[int, ...]:
    row, column = divmod(position, size)
    neighbors = []
    if row > 0:
        neighbors.append(position - size)
    if column > 0:
        neighbors.append(position - 1)
    if row < size - 1:
        neighbors.append(position + size)
    if column < size - 1:
        neighbors.append(position + 1)
    return tuple(neighbors)


def swap_blank(board: Board, blank: int, neighbor: int) -> Board:
    tiles = list(board)
    tiles[blank], tiles[neighbor] = tiles[neighbor], tiles[blank]
    return tuple(tiles)


def increasing_subsequence_length(values: list[int]) -> int:
    # tails[i] is the smallest final value of a subsequence of length i + 1.
    tails: list[int] = []
    for value in values:
        index = bisect_left(tails, value)
        if index == len(tails):
            tails.append(value)
        else:
            tails[index] = value
    return len(tails)


class Puzzle:
    def __init__(self, size: int):
        self.size = size
        self.goal = snail_goal(size)
        self.neighbors = tuple(neighbor_indices(size, index) for index in range(size * size))
        self.coordinates = tuple(divmod(index, size) for index in range(size * size))
        goal_positions = [0] * (size * size)
        for position, tile in enumerate(self.goal):
            goal_positions[tile] = position
        self.goal_positions = tuple(goal_positions)
        self.goal_coordinates = tuple(self.coordinates[position] for position in goal_positions)

    def scramble(self, steps: int, seed: int | None) -> Board:
        rng = random.Random(seed)
        tiles = list(self.goal)
        blank = self.goal_positions[0]
        previous = None
        for _ in range(steps):
            neighbor = rng.choice([index for index in self.neighbors[blank] if index != previous])
            tiles[blank], tiles[neighbor] = tiles[neighbor], tiles[blank]
            previous, blank = blank, neighbor
        return tuple(tiles)

    def is_solvable(self, board: Board) -> bool:
        # A permutation with k cycles over m elements has parity (m - k) % 2.
        visited = bytearray(len(board))
        cycles = 0
        for start in range(len(board)):
            if visited[start]:
                continue
            cycles += 1
            position = start
            while not visited[position]:
                visited[position] = 1
                position = self.goal_positions[board[position]]

        row, column = self.coordinates[board.index(0)]
        goal_row, goal_column = self.goal_coordinates[0]
        blank_distance = abs(row - goal_row) + abs(column - goal_column)
        return (len(board) - cycles) % 2 == blank_distance % 2

    def misplaced(self, board: Board) -> int:
        return sum(tile != 0 and tile != goal_tile for tile, goal_tile in zip(board, self.goal))

    def manhattan(self, board: Board) -> int:
        distance = 0
        for tile, (row, column) in zip(board, self.coordinates):
            if tile:
                goal_row, goal_column = self.goal_coordinates[tile]
                distance += abs(row - goal_row) + abs(column - goal_column)
        return distance

    def linear_conflict(self, board: Board) -> int:
        departures = 0
        for index in range(self.size):
            start = index * self.size
            row_goals = [
                self.goal_coordinates[tile][1]
                for tile in board[start : start + self.size]
                if tile and self.goal_coordinates[tile][0] == index
            ]
            column_goals = [
                self.goal_coordinates[tile][0]
                for tile in board[index::self.size]
                if tile and self.goal_coordinates[tile][1] == index
            ]
            departures += len(row_goals) - increasing_subsequence_length(row_goals)
            departures += len(column_goals) - increasing_subsequence_length(column_goals)
        return self.manhattan(board) + 2 * departures


@dataclass(slots=True)
class SearchNode:
    board: Board
    blank: int
    moves: int
    estimate: int
    predecessor: SearchNode | None = None


@dataclass(slots=True)
class SearchResult:
    selected: int
    peak_states: int
    path: list[Board]


def search(
    puzzle: Puzzle, start: Board, heuristic: str, strategy: str = "astar"
) -> SearchResult | None:
    if not puzzle.is_solvable(start):
        return None

    estimate = None
    if strategy != "uniform-cost":
        estimate = {
            "manhattan": puzzle.manhattan,
            "misplaced": puzzle.misplaced,
            "linear-conflict": puzzle.linear_conflict,
        }[heuristic]
    priority = {
        "astar": lambda moves, estimate: (moves + estimate, estimate),
        "uniform-cost": lambda moves, estimate: (moves, 0),
        "greedy": lambda moves, estimate: (estimate, 0),
    }[strategy]

    initial = SearchNode(start, start.index(0), 0, estimate(start) if estimate is not None else 0)
    known = {start: initial}
    order = count()
    opened = [(priority(0, initial.estimate), next(order), 0, initial)]
    selected = 0

    while opened:
        _, _, queued_moves, node = heappop(opened)
        # Updating a discovered state can leave an older entry in the heap.
        if queued_moves != node.moves:
            continue
        selected += 1
        if node.board == puzzle.goal:
            path = []
            predecessor = node
            while predecessor is not None:
                path.append(predecessor.board)
                predecessor = predecessor.predecessor
            path.reverse()
            return SearchResult(selected, len(known), path)

        moves = node.moves + 1
        for neighbor in puzzle.neighbors[node.blank]:
            board = swap_blank(node.board, node.blank, neighbor)
            successor = known.get(board)
            if successor is None:
                remaining = estimate(board) if estimate is not None else 0
                successor = SearchNode(board, neighbor, moves, remaining, node)
                known[board] = successor
            elif moves < successor.moves:
                successor.moves = moves
                successor.predecessor = node
            else:
                continue
            heappush(opened, (priority(moves, successor.estimate), next(order), moves, successor))
    return None


def print_result(result: SearchResult, size: int) -> None:
    print(f"States selected: {result.selected}")
    print(f"Peak states in memory: {result.peak_states}")
    print(f"Moves: {len(result.path) - 1}")
    width = len(str(size * size - 1))
    for board in result.path:
        print()
        for offset in range(0, len(board), size):
            print(" ".join(f"{tile:{width}d}" for tile in board[offset : offset + size]))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    solve = commands.add_parser("solve", help="read a starting board from a file")
    solve.add_argument("file", help="path to a board file")
    generate = commands.add_parser("random", help="generate and solve a scrambled board")
    generate.add_argument("size", type=int, help="board width, at least 3")
    generate.add_argument("--scramble", type=int, default=20, metavar="STEPS",
                          help="number of random legal moves from the goal (default: 20)")
    generate.add_argument("--seed", type=int, help="seed for repeatable scrambles")
    for command in (solve, generate):
        command.add_argument("--heuristic", choices=HEURISTICS, default="manhattan",
                             help="heuristic to use (default: manhattan)")
        command.add_argument("--search", choices=SEARCH_MODES, default="astar",
                             help="search strategy to use (default: astar)")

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


if __name__ == "__main__":
    sys.exit(main())
