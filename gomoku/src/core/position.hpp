#pragma once

#include "core/board.hpp"

namespace gomoku {

enum class Outcome : std::uint8_t { Playing, BlackWins, WhiteWins, Draw };
enum class Error : std::uint8_t { None, Outside, Occupied, DoubleThree, Finished };

constexpr Outcome winner(Stone stone) {
    return stone == Stone::Black ? Outcome::BlackWins : Outcome::WhiteWins;
}

struct Rules {
    bool captures = true;
    bool endgameCapture = true;
    bool doubleThree = true;
    bool operator==(const Rules&) const = default;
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
