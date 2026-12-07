#pragma once

#include <array>
#include <cstdint>

namespace gomoku {

constexpr int side = 19;
constexpr int area = side * side;
constexpr int center = area / 2;
constexpr int lineCount = 6 * side - 2;
using Cell = int;

enum class Stone : std::uint8_t { Empty, Black, White };
enum class Outcome : std::uint8_t { Playing, BlackWins, WhiteWins, Draw };
enum class Error : std::uint8_t { None, Outside, Occupied, DoubleThree, Finished };

constexpr Stone other(Stone stone) { return stone == Stone::Black ? Stone::White : Stone::Black; }
constexpr int color(Stone stone) { return static_cast<int>(stone) - 1; }
constexpr Outcome winner(Stone stone) {
    return stone == Stone::Black ? Outcome::BlackWins : Outcome::WhiteWins;
}
constexpr bool onBoard(int row, int column) {
    return row >= 0 && row < side && column >= 0 && column < side;
}
constexpr bool validCell(Cell cell) { return cell >= 0 && cell < area; }
constexpr bool proAllows(Cell cell, int placements) {
    if (placements == 0)
        return cell == center;
    if (placements != 2)
        return true;
    const int row = cell / side;
    const int column = cell % side;
    return row < side / 2 - 2 || row > side / 2 + 2 ||
           column < side / 2 - 2 || column > side / 2 + 2;
}

struct Rules {
    bool captures = true;
    bool endgameCapture = true;
    bool doubleThree = true;
    bool operator==(const Rules&) const = default;
};

struct Captures {
    std::array<Cell, 16> cells{};
    int count = 0;
};

struct Pattern {
    int fours = 0;
    int threes = 0;
    int twos = 0;
    bool five = false;
};

class Board {
public:
    Stone at(Cell cell) const { return cells_[cell]; }
    int count() const { return count_; }
    int neighbors(Cell cell) const { return nearby_[cell]; }
    std::uint64_t key() const { return key_; }

    void set(Cell cell, Stone stone);
    Captures capturesAt(Cell cell, Stone stone) const;
    Pattern patternAt(Cell cell, Stone stone) const;
    int freeThrees(Cell cell, Stone stone) const;
    bool makesFive(Cell cell, Stone stone) const;
    bool hasFive(Stone stone) const;
    bool mightWinNext(Stone stone, int neededCaptures) const;
    int evaluation(Stone stone) const;
    int captureOptions(Stone stone) const { return rays_[color(stone)]; }

private:
    std::array<Stone, area> cells_{};
    std::array<std::uint8_t, area> nearby_{};
    std::array<std::array<std::uint32_t, lineCount>, 2> lines_{};
    std::array<int, lineCount> scores_{};
    std::array<std::array<std::uint32_t, lineCount>, 2> finishing_{};
    std::array<std::array<int, lineCount>, 2> captureRays_{};
    std::array<int, 2> finishes_{};
    std::array<int, 2> rays_{};
    std::uint64_t key_ = 0;
    int count_ = 0;
    int score_ = 0;
};

struct MoveUndo {
    Cell cell = -1;
    Stone mover = Stone::Empty;
    Stone pending = Stone::Empty;
    Outcome outcome = Outcome::Playing;
    Captures removed;
};

class Position {
public:
    Board board;
    Rules rules;
    Stone turn = Stone::Black;
    Stone pending = Stone::Empty;
    Outcome outcome = Outcome::Playing;
    std::array<int, 2> captured{};

    Error legal(Cell cell) const;
    Error play(Cell cell, MoveUndo& undo);
    void unplay(const MoveUndo& undo);
    std::uint64_t key() const;

private:
    bool canAnswerFive(Stone defender);
    bool hasLegalMove() const;
};

} // namespace gomoku
