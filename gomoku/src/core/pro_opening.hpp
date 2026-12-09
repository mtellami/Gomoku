#pragma once

#include "core/board.hpp"

namespace gomoku {

constexpr bool proAllows(Cell cell, int placements) {
    if (placements == 0)
        return cell == center;
    if (placements != 2)
        return true;
    const int row = cell / side;
    const int column = cell % side;
    return row < side / 2 - 2 || row > side / 2 + 2 || column < side / 2 - 2 || column > side / 2 + 2;
}

} // namespace gomoku
