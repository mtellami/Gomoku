#include "ai/computer_player.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace gomoku {
namespace {

Cell openingCell(const Session& game) {
    constexpr std::array<Cell, 13> choices{
        center,
        center + 1,
        center + side,
        center - side - 1,
        center + 2 * side,
        center - 2,
        center - side + 1,
        center + side + 2,
        center - 2 * side - 1,
        center + 3,
        center - 3 * side,
        center + 3 * side + 1,
        center + 3 * side - 1,
    };
    if (game.phase() == Phase::ExtraStones) {
        const Stone mover = game.placingStone();
        int best = -1;
        int balance = 100000;
        for (Cell cell : choices) {
            if (!game.placementError(cell).empty())
                continue;
            Position trial = game.position();
            trial.board.set(cell, mover);
            const int score = std::abs(evaluate(trial, Stone::White));
            if (score < balance) {
                best = cell;
                balance = score;
            }
        }
        if (best >= 0)
            return best;
    }
    for (Cell cell : choices)
        if (game.placementError(cell).empty())
            return cell;
    for (Cell cell = 0; cell < area; ++cell)
        if (game.placementError(cell).empty())
            return cell;
    return -1;
}

} // namespace

Decision computerDecision(const Session& session, int budgetMs, const std::stop_token& stop) {
    using Clock = std::chrono::steady_clock;
    const auto started = Clock::now();
    SearchOptions options;
    options.budget = std::chrono::milliseconds(std::max(0, budgetMs));
    Decision result;
    switch (session.phase()) {
    case Phase::FirstStones:
    case Phase::ExtraStones:
        result.action.cell = openingCell(session);
        break;
    case Phase::SecondChoice:
    case Phase::FirstChoice: {
        Position trial = session.position();
        trial.turn = Stone::White;
        options.depth = 3;
        options.budget = std::min(options.budget, std::chrono::milliseconds(90));
        result.search = findMove(trial, options, stop);
        const int white = result.search.depth ? result.search.score : evaluate(trial, Stone::White);
        if (session.phase() == Phase::SecondChoice && session.settings().opening == Opening::Swap2 &&
            std::abs(white) < 25)
            result.action.kind = ActionKind::AddStones;
        else
            result.action.kind = white >= 0 ? ActionKind::TakeWhite : ActionKind::TakeBlack;
        break;
    }
    case Phase::Play: {
        if (session.settings().opening == Opening::Pro && session.eventCount() < 3)
            options.proPlacements = session.eventCount();
        result.search = findMove(session.position(), options, stop);
        result.action.cell = result.search.move;
        break;
    }
    }
    result.search.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started);
    return result;
}

} // namespace gomoku
