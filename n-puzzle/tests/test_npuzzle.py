from collections import deque
from io import StringIO
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

from src.board import Puzzle, snail_goal
from src.cli import parse_board
from src.heuristics import HEURISTICS, linear_conflict, manhattan, misplaced
from src.search import search


ROOT = Path(__file__).resolve().parents[1]
GOAL_3 = (1, 2, 3, 8, 0, 4, 7, 6, 5)
GOAL_4 = (1, 2, 3, 4, 12, 13, 14, 5, 11, 0, 15, 6, 10, 9, 8, 7)
ONE_MOVE_3 = (1, 0, 3, 8, 2, 4, 7, 6, 5)


def file_contents(size, board):
    rows = [board[index : index + size] for index in range(0, len(board), size)]
    return f"{size}\n" + "".join(" ".join(map(str, row)) + "\n" for row in rows)


def reference_distances():
    """Find exact distances independently by traversing backward from the 3x3 goal."""
    distances = {GOAL_3: 0}
    pending = deque([(GOAL_3, 4)])
    while pending:
        board, blank = pending.popleft()
        row, column = divmod(blank, 3)
        for next_row, next_column in (
            (row + 1, column), (row - 1, column), (row, column + 1), (row, column - 1)
        ):
            if 0 <= next_row < 3 and 0 <= next_column < 3:
                neighbor = next_row * 3 + next_column
                tiles = list(board)
                tiles[neighbor], tiles[blank] = tiles[blank], tiles[neighbor]
                state = tuple(tiles)
                if state not in distances:
                    distances[state] = distances[board] + 1
                    pending.append((state, neighbor))
    return distances


class SolverTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.puzzle = Puzzle(3)
        cls.distances = reference_distances()
        cls.examples_by_distance = {}
        for board, distance in cls.distances.items():
            cls.examples_by_distance.setdefault(distance, board)

    def assert_solution(self, path, size, start, goal):
        self.assertEqual(path[0], start)
        self.assertEqual(path[-1], goal)
        for board, successor in zip(path, path[1:]):
            blank = board.index(0)
            next_blank = successor.index(0)
            row, column = divmod(blank, size)
            next_row, next_column = divmod(next_blank, size)
            self.assertEqual(abs(row - next_row) + abs(column - next_column), 1)
            self.assertEqual(board[next_blank], successor[blank])
            self.assertEqual(
                {index for index in range(len(board)) if board[index] != successor[index]},
                {blank, next_blank},
            )

    def run_cli(self, *arguments, timeout=10):
        return subprocess.run(
            [str(ROOT / "npuzzle"), *map(str, arguments)],
            cwd=ROOT, capture_output=True, text=True, timeout=timeout,
        )

    def solve_file(self, content, *arguments, timeout=10):
        with TemporaryDirectory() as directory:
            filename = Path(directory) / "board.txt"
            filename.write_text(content, encoding="utf-8")
            return self.run_cli("solve", filename, *arguments, timeout=timeout)

    def read_solution(self, process):
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(process.stderr, "")
        metrics, *boards = process.stdout.strip().split("\n\n")
        stats = {
            label: int(value)
            for label, value in (line.split(": ") for line in metrics.splitlines())
        }
        path = [tuple(map(int, board.split())) for board in boards]
        self.assertEqual(stats["Moves"], len(path) - 1)
        self.assertGreaterEqual(stats["Peak states in memory"], len(path))
        return stats, path

    def test_snail_goal_matches_generator(self):
        self.assertEqual(snail_goal(3), GOAL_3)
        self.assertEqual(snail_goal(4), GOAL_4)
        generator = ROOT / "assets" / "npuzzle-gen.py"
        for size in (3, 4, 5, 17):
            with self.subTest(size=size):
                sample = subprocess.check_output(
                    [sys.executable, str(generator), str(size), "-s", "-i", "0"],
                    text=True, timeout=5,
                )
                self.assertEqual(parse_board(StringIO(sample)), (size, snail_goal(size)))
                stats, path = self.read_solution(self.solve_file(sample))
                self.assertEqual(stats["Moves"], 0)
                self.assertEqual(path, [snail_goal(size)])

    def test_appendix_formats(self):
        sample = "# this is a comment\n\n3\n3 2 6 #another comment\n1 4 0\n8 7 5\n"
        self.assertEqual(parse_board(StringIO(sample)), (3, (3, 2, 6, 1, 4, 0, 8, 7, 5)))
        aligned = "4\n 0 10 5 7\n11 14 4 8\n 1 2 6 13\n12 3 15 9\n"
        unaligned = "4\n0 10 5 7\n11 14 4 8\n1 2 6 13\n12 3 15 9\n"
        self.assertEqual(parse_board(StringIO(aligned)), parse_board(StringIO(unaligned)))

    def test_invalid_files_and_arguments(self):
        valid = file_contents(3, GOAL_3)
        invalid = (
            "",
            "3 4\n" + valid[2:],
            "2\n0 1\n2 3\n",
            valid + "1 2 3\n",
            valid.rsplit("\n", 2)[0],
            valid.replace("1 2 3", "1 2"),
            valid.replace("1 2 3", "1 2 3 4"),
            valid.replace("1 2 3", "0 2 3"),
            valid.replace("1 2 3", "9 2 3"),
            valid.replace("1 2 3", "-1 2 3"),
            valid.replace("1 2 3", "x 2 3"),
        )
        for content in invalid:
            with self.subTest(content=content):
                process = self.solve_file(content)
                self.assertEqual(process.returncode, 2)
                self.assertIn("error:", process.stderr)
        for arguments in (
            ("random", 2),
            ("random", 3, "--scramble", -1),
            ("random", 3, "--heuristic", "unknown"),
            ("random", 3, "--search", "unknown"),
            (),
        ):
            with self.subTest(arguments=arguments):
                self.assertEqual(self.run_cli(*arguments).returncode, 2)
        with TemporaryDirectory() as directory:
            process = self.run_cli("solve", Path(directory) / "missing.txt")
            self.assertEqual(process.returncode, 2)

    def test_non_blank_swap_is_unsolvable(self):
        for size in (3, 4, 17):
            with self.subTest(size=size):
                board = list(snail_goal(size))
                board[0], board[1] = board[1], board[0]
                process = self.solve_file(file_contents(size, board), timeout=2)
                self.assertEqual(process.returncode, 1)
                self.assertEqual(process.stdout, "Puzzle is unsolvable.\n")
                self.assertEqual(process.stderr, "")

    def test_search_metrics_on_small_paths(self):
        for start, selected, peak, path in (
            (GOAL_3, 1, 1, [GOAL_3]),
            (ONE_MOVE_3, 2, 4, [ONE_MOVE_3, GOAL_3]),
        ):
            with self.subTest(start=start):
                stats, actual = self.read_solution(self.solve_file(file_contents(3, start)))
                self.assertEqual(stats["States selected"], selected)
                self.assertEqual(stats["Peak states in memory"], peak)
                self.assertEqual(actual, path)

    def test_heuristics_are_admissible_on_reference_boards(self):
        overlapping = (3, 2, 1, 8, 0, 4, 7, 5, 6)
        self.assertEqual(
            linear_conflict(self.puzzle, overlapping),
            manhattan(self.puzzle, overlapping) + 6,
        )
        examples = list(self.examples_by_distance.values()) + [overlapping]
        examples += list(self.distances)[::211]
        for board in examples:
            with self.subTest(board=board):
                misplaced_distance = misplaced(self.puzzle, board)
                manhattan_distance = manhattan(self.puzzle, board)
                conflicts = linear_conflict(self.puzzle, board)
                self.assertTrue(self.puzzle.is_solvable(board))
                self.assertLessEqual(misplaced_distance, manhattan_distance)
                self.assertLessEqual(manhattan_distance, conflicts)
                self.assertLessEqual(conflicts, self.distances[board])

    def test_astar_finds_reference_optimal_paths(self):
        for heuristic in HEURISTICS:
            for distance in (0, 1, 10, 20, 30):
                with self.subTest(heuristic=heuristic, distance=distance):
                    board = self.examples_by_distance[distance]
                    result = search(self.puzzle, board, heuristic)
                    self.assertIsNotNone(result)
                    self.assertEqual(len(result.path) - 1, distance)
                    self.assert_solution(result.path, 3, board, GOAL_3)

    def test_hardest_board_with_default_manhattan(self):
        distance = max(self.examples_by_distance)
        board = self.examples_by_distance[distance]
        stats, path = self.read_solution(self.solve_file(file_contents(3, board), timeout=5))
        self.assertEqual(stats["Moves"], distance)
        self.assert_solution(path, 3, board, GOAL_3)

    def test_uniform_cost_finds_reference_optimal_paths(self):
        for distance in (0, 1, 10, 20, 30):
            with self.subTest(distance=distance):
                board = self.examples_by_distance[distance]
                result = search(self.puzzle, board, "manhattan", "uniform-cost")
                self.assertIsNotNone(result)
                self.assertEqual(len(result.path) - 1, distance)
                self.assert_solution(result.path, 3, board, GOAL_3)

        board = self.examples_by_distance[20]
        content = file_contents(3, board)
        first = self.solve_file(content, "--search", "uniform-cost")
        second = self.solve_file(content, "--search", "uniform-cost", "--heuristic", "linear-conflict")
        stats, path = self.read_solution(first)
        self.assertEqual(stats["Moves"], 20)
        self.assert_solution(path, 3, board, GOAL_3)
        self.assertEqual(first.stdout, second.stdout)
        self.assertEqual(second.returncode, 0, second.stderr)

    def test_greedy_can_return_a_longer_valid_path(self):
        board = self.examples_by_distance[30]
        process = self.solve_file(file_contents(3, board), "--search", "greedy")
        stats, path = self.read_solution(process)
        self.assertGreater(stats["Moves"], self.distances[board])
        self.assert_solution(path, 3, board, GOAL_3)

    def test_seeded_large_scrambles_and_zero_steps(self):
        for size in (4, 5, 17):
            with self.subTest(size=size):
                arguments = ("random", size, "--scramble", 6, "--seed", 42,
                             "--heuristic", "linear-conflict")
                first = self.run_cli(*arguments)
                second = self.run_cli(*arguments)
                self.assertEqual(first.stdout, second.stdout)
                stats, path = self.read_solution(first)
                self.assertGreater(stats["Moves"], 0)
                self.assertLessEqual(stats["Moves"], 6)
                self.assert_solution(path, size, Puzzle(size).scramble(6, 42), snail_goal(size))
        stats, path = self.read_solution(self.run_cli("random", 3, "--scramble", 0))
        self.assertEqual(stats["Moves"], 0)
        self.assertEqual(path, [GOAL_3])
