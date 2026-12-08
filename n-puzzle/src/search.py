"""Shared priority-queue search for A*, uniform-cost, and greedy."""

from __future__ import annotations

from dataclasses import dataclass
from heapq import heappop, heappush
from itertools import count

from .board import Board, Puzzle, swap_blank
from .heuristics import HEURISTICS


# Each mode supplies a primary priority and a tie-breaker. The frontier
# then breaks any remaining ties by insertion order.
SEARCH_PRIORITIES = {
    "astar": lambda moves, estimate: (moves + estimate, estimate),
    "uniform-cost": lambda moves, estimate: (moves, 0),
    "greedy": lambda moves, estimate: (estimate, 0),
}


@dataclass(slots=True)
class _SearchNode:
    board: Board
    blank_index: int
    moves_from_start: int
    estimate: int
    predecessor: _SearchNode | None = None


@dataclass(slots=True)
class SearchResult:
    selected: int
    peak_states: int
    path: list[Board]


def _zero_estimate(_puzzle: Puzzle, _board: Board) -> int:
    return 0


def _reconstruct_path(goal_node: _SearchNode) -> list[Board]:
    path = []
    node: _SearchNode | None = goal_node
    while node is not None:
        path.append(node.board)
        node = node.predecessor
    path.reverse()
    return path


def search(
    puzzle: Puzzle, start: Board, heuristic: str, strategy: str = "astar"
) -> SearchResult | None:
    if not puzzle.is_solvable(start):
        return None

    estimate = _zero_estimate if strategy == "uniform-cost" else HEURISTICS[heuristic]
    priority = SEARCH_PRIORITIES[strategy]
    initial = _SearchNode(start, start.index(0), 0, estimate(puzzle, start))
    discovered = {start: initial}
    insertion_order = count()
    frontier = [(priority(0, initial.estimate), next(insertion_order), 0, initial)]
    selected = 0

    while frontier:
        _, _, queued_moves, node = heappop(frontier)
        # A cheaper path can leave an outdated entry for this node in the heap.
        if queued_moves != node.moves_from_start:
            continue

        selected += 1
        if node.board == puzzle.goal:
            # Discovered boards stay in memory, so the final count is the peak.
            return SearchResult(selected, len(discovered), _reconstruct_path(node))

        moves_from_start = node.moves_from_start + 1
        for neighbor in puzzle.neighbors[node.blank_index]:
            board = swap_blank(node.board, node.blank_index, neighbor)
            successor = discovered.get(board)
            if successor is None:
                successor = _SearchNode(
                    board, neighbor, moves_from_start, estimate(puzzle, board), node
                )
                discovered[board] = successor
            elif moves_from_start < successor.moves_from_start:
                successor.moves_from_start = moves_from_start
                successor.predecessor = node
            else:
                continue

            heappush(
                frontier,
                (
                    priority(moves_from_start, successor.estimate),
                    next(insertion_order),
                    moves_from_start,
                    successor,
                ),
            )
    return None
