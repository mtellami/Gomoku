"""Lower bounds on the number of moves remaining."""

from bisect import bisect_left
from collections.abc import Callable

from .board import Board, Puzzle


def misplaced(puzzle: Puzzle, board: Board) -> int:
    """Count numbered tiles outside their goal cells."""
    return sum(
        tile != 0 and tile != goal_tile for tile, goal_tile in zip(board, puzzle.goal)
    )


def manhattan(puzzle: Puzzle, board: Board) -> int:
    """Sum the horizontal and vertical distances of numbered tiles to their goals."""
    distance = 0
    for tile, (row, column) in zip(board, puzzle.coordinates):
        if tile:
            goal_row, goal_column = puzzle.goal_coordinates[tile]
            distance += abs(row - goal_row) + abs(column - goal_column)
    return distance


def _increasing_subsequence_length(values: list[int]) -> int:
    """Return the length of the longest strictly increasing subsequence."""
    # tails[i] is the smallest final value of a subsequence of length i + 1.
    tails: list[int] = []
    for value in values:
        index = bisect_left(tails, value)
        if index == len(tails):
            tails.append(value)
        else:
            tails[index] = value
    return len(tails)


def linear_conflict(puzzle: Puzzle, board: Board) -> int:
    """Add the cost of clearing row and column conflicts to Manhattan distance.

    Use the longest increasing subsequence in each goal row and column to
    bound the number of tiles that can stay. Add two moves for each required
    departure to account for leaving the line and returning to it.
    """
    departures = 0
    for index in range(puzzle.size):
        row_start = index * puzzle.size
        row_goals = [
            puzzle.goal_coordinates[tile][1]
            for tile in board[row_start : row_start + puzzle.size]
            if tile and puzzle.goal_coordinates[tile][0] == index
        ]
        column_goals = [
            puzzle.goal_coordinates[tile][0]
            for tile in board[index :: puzzle.size]
            if tile and puzzle.goal_coordinates[tile][1] == index
        ]
        # Tiles that stay in this row or column must retain their relative
        # order. A longest increasing subsequence bounds how many can stay.
        departures += len(row_goals) - _increasing_subsequence_length(row_goals)
        departures += len(column_goals) - _increasing_subsequence_length(column_goals)

    # Each required departure costs a move out and a move back on that axis.
    return manhattan(puzzle, board) + 2 * departures


HEURISTICS: dict[str, Callable[[Puzzle, Board], int]] = {
    "manhattan": manhattan,
    "misplaced": misplaced,
    "linear-conflict": linear_conflict,
}
