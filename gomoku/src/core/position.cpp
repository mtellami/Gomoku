#include "core/position.hpp"

#include "core/hash.hpp"

namespace gomoku {

Error Position::legal(Cell cell) const {
    if (outcome != Outcome::Playing)
        return Error::Finished;
    if (!validCell(cell))
        return Error::Outside;
    if (board.at(cell) != Stone::Empty)
        return Error::Occupied;
    if (rules.doubleThree && board.neighbors(cell) >= 2 &&
        (!rules.captures || board.capturesAt(cell, turn).count == 0) && board.freeThrees(cell, turn) >= 2)
        return Error::DoubleThree;
    return Error::None;
}

bool Position::canAnswerFive(Stone defender) {
    const Stone claimant = other(defender);
    for (Cell cell = 0; cell < area; ++cell) {
        if (board.at(cell) != Stone::Empty || board.neighbors(cell) < 2)
            continue;
        const Captures targets = board.capturesAt(cell, defender);
        if (targets.count == 0)
            continue;
        if (captured[color(defender)] + targets.count >= 10)
            return true;
        for (int i = 0; i < targets.count; ++i)
            board.set(targets.cells[i], Stone::Empty);
        const bool breaksLine = !board.hasFive(claimant);
        for (int i = 0; i < targets.count; ++i)
            board.set(targets.cells[i], claimant);
        if (breaksLine)
            return true;
    }
    return false;
}

bool Position::hasLegalMove() const {
    if (board.count() == area)
        return false;
    for (Cell cell = 0; cell < area; ++cell)
        if (board.at(cell) == Stone::Empty && legal(cell) == Error::None)
            return true;
    return false;
}

Error Position::play(Cell cell, MoveUndo& undo) {
    const Error error = legal(cell);
    if (error != Error::None)
        return error;

    const Stone mover = turn;
    const Stone defender = other(mover);
    undo = {cell, mover, pending, outcome, rules.captures ? board.capturesAt(cell, mover) : Captures{}};
    const bool makesLine = board.makesFive(cell, mover);
    board.set(cell, mover);
    for (int i = 0; i < undo.removed.count; ++i)
        board.set(undo.removed.cells[i], Stone::Empty);
    captured[color(mover)] += undo.removed.count;

    turn = defender;
    pending = Stone::Empty;
    if (captured[color(mover)] >= 10)
        outcome = winner(mover);
    else if (undo.pending != Stone::Empty && board.hasFive(undo.pending))
        outcome = winner(undo.pending);
    else if (makesLine) {
        if (rules.captures && rules.endgameCapture && canAnswerFive(defender))
            pending = mover;
        else
            outcome = winner(mover);
    }
    if (outcome == Outcome::Playing && !hasLegalMove())
        outcome = pending == Stone::Empty ? Outcome::Draw : winner(pending);
    return Error::None;
}

void Position::unplay(const MoveUndo& undo) {
    turn = undo.mover;
    board.set(undo.cell, Stone::Empty);
    for (int i = 0; i < undo.removed.count; ++i)
        board.set(undo.removed.cells[i], other(turn));
    captured[color(turn)] -= undo.removed.count;
    pending = undo.pending;
    outcome = undo.outcome;
}

std::uint64_t Position::key() const {
    return board.key() ^ detail::mixHash(area * 2 + static_cast<int>(turn) + 4 * static_cast<int>(pending) +
                                         16 * captured[0] + 256 * captured[1]);
}

} // namespace gomoku
