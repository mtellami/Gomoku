"""Board layout, legal moves, and solvability."""

import random

Board = tuple[int, ...]


def snail_goal(size: int) -> Board:
    """Return the row-major goal with tiles numbered clockwise toward the blank."""
    positions = []
    for start in range((size + 1) // 2):
        end = size - 1 - start
        # Follow this layer clockwise, visiting each corner once.
        positions.extend(start * size + column for column in range(start, end + 1))
        positions.extend(row * size + end for row in range(start + 1, end + 1))
        if start < end:
            positions.extend(
                end * size + column for column in range(end - 1, start - 1, -1)
            )
            positions.extend(row * size + start for row in range(end - 1, start, -1))
    board = [0] * (size * size)
    for tile, position in enumerate(positions[:-1], start=1):
        board[position] = tile
    return tuple(board)


def _neighbor_indices(size: int, position: int) -> tuple[int, ...]:
    """Return the in-bounds orthogonal neighbors of a flat board index."""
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


def swap_blank(board: Board, blank_index: int, neighbor: int) -> Board:
    """Return a new board after sliding the given neighbor into the blank."""
    tiles = list(board)
    tiles[blank_index], tiles[neighbor] = tiles[neighbor], tiles[blank_index]
    return tuple(tiles)


class Puzzle:
    """A snail goal and the precomputed geometry for boards of one size."""

    def __init__(self, size: int):
        """Precompute legal neighbors, cell coordinates, and goal locations."""
        self.size = size
        self.goal = snail_goal(size)
        self.neighbors = tuple(
            _neighbor_indices(size, index) for index in range(size * size)
        )
        self.coordinates = tuple(divmod(index, size) for index in range(size * size))
        goal_positions = [0] * (size * size)
        for position, tile in enumerate(self.goal):
            goal_positions[tile] = position
        self.goal_positions = tuple(goal_positions)
        self.goal_coordinates = tuple(
            self.coordinates[position] for position in goal_positions
        )

    def scramble(self, steps: int, seed: int | None) -> Board:
        """Generate a solvable board by making random legal slides from the goal.

        Skip immediate reversals. A seed makes the walk repeatable. The
        shortest solution can be shorter than the number of slides taken.
        """
        rng = random.Random(seed)
        tiles = list(self.goal)
        blank_index = self.goal_positions[0]
        previous_blank = None
        for _ in range(steps):
            neighbors = self.neighbors[blank_index]
            neighbor = rng.choice(
                [index for index in neighbors if index != previous_blank]
            )
            tiles[blank_index], tiles[neighbor] = tiles[neighbor], tiles[blank_index]
            previous_blank, blank_index = blank_index, neighbor
        return tuple(tiles)

    def is_solvable(self, board: Board) -> bool:
        """Check whether the board can reach this puzzle's snail goal."""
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

        # A permutation with k cycles over m positions has parity (m - k) % 2.
        permutation_parity = (len(board) - cycles) % 2
        row, column = self.coordinates[board.index(0)]
        goal_row, goal_column = self.goal_coordinates[0]
        blank_distance = abs(row - goal_row) + abs(column - goal_column)
        blank_distance_parity = blank_distance % 2

        # Each slide swaps two tiles and moves the blank to the opposite
        # checkerboard color, so both parities flip together.
        return permutation_parity == blank_distance_parity
