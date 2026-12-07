#include "session.hpp"

#include <algorithm>
#include <cmath>

namespace gomoku {
namespace {

constexpr std::string_view boardError(Error error) {
    switch (error) {
    case Error::None: return {};
    case Error::Outside: return "Choose an intersection on the board.";
    case Error::Occupied: return "That intersection is occupied.";
    case Error::DoubleThree: return "That move would create a double-three.";
    case Error::Finished: return "The game has ended.";
    }
    return "Invalid move.";
}

Cell openingCell(const Session& game) {
    constexpr std::array<Cell, 13> choices{
        center, center + 1, center + side, center - side - 1,
        center + 2 * side, center - 2, center - side + 1,
        center + side + 2, center - 2 * side - 1, center + 3,
        center - 3 * side, center + 3 * side + 1, center + 3 * side - 1,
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

Session::Session(Settings settings) : settings_(settings) {
    if (settings_.mode == Mode::Spectator)
        settings_.time = TimeControl::Untimed;
    if (!settings_.rules.captures)
        settings_.rules.endgameCapture = false;
    position_.rules = settings_.rules;
    if (settings_.opening == Opening::Swap || settings_.opening == Opening::Swap2)
        phase_ = Phase::FirstStones;
    if (timed())
        remaining_.fill(settings_.time == TimeControl::FiveMinutes ? 300000 : 600000);
}

int Session::activeSeat() const {
    switch (phase_) {
    case Phase::FirstStones:
    case Phase::FirstChoice:
        return 0;
    case Phase::SecondChoice:
    case Phase::ExtraStones:
        return 1;
    case Phase::Play:
        return seat(position_.turn);
    }
    return 0;
}

bool Session::isComputer(int player) const {
    return settings_.mode == Mode::Spectator ||
        (settings_.mode == Mode::Computer && player != settings_.humanSeat);
}

int Session::winningSeat() const {
    if (timedOut_ >= 0)
        return 1 - timedOut_;
    if (position_.outcome == Outcome::BlackWins)
        return seat(Stone::Black);
    if (position_.outcome == Outcome::WhiteWins)
        return seat(Stone::White);
    return -1;
}

Stone Session::placingStone() const {
    switch (phase_) {
    case Phase::FirstStones:
    case Phase::ExtraStones:
        return (position_.board.count() % 2) == 0 ? Stone::Black : Stone::White;
    case Phase::SecondChoice:
    case Phase::FirstChoice:
        return Stone::Empty;
    case Phase::Play:
        return position_.turn;
    }
    return Stone::Empty;
}

std::string_view Session::placementError(Cell cell) const {
    if (finished())
        return boardError(Error::Finished);
    if (!validCell(cell))
        return boardError(Error::Outside);
    if (placingStone() == Stone::Empty)
        return "Choose a color before playing another stone.";
    if (phase_ != Phase::Play)
        return position_.board.at(cell) == Stone::Empty ? std::string_view{} : boardError(Error::Occupied);
    if (settings_.opening == Opening::Pro && !proAllows(cell, eventCount_)) {
        if (eventCount_ == 0)
            return "Pro requires Black to start at the center.";
        return "Pro requires Black's second stone outside the central 5×5.";
    }
    return boardError(position_.legal(cell));
}

std::string_view Session::apply(Action action, int milliseconds) {
    if (finished())
        return boardError(Error::Finished);
    if (eventCount_ == historyCapacity)
        return "The move history is full.";
    if (milliseconds < 0)
        return "Invalid elapsed time.";

    const int actor = activeSeat();
    if (action.kind == ActionKind::Timeout) {
        if (!timed() || milliseconds < remaining_[actor])
            return "The clock has not expired.";
        remaining_[actor] = 0;
        timedOut_ = actor;
        events_[eventCount_++] = {action, milliseconds};
        return {};
    }
    if (timed() && milliseconds >= remaining_[actor])
        return "Time has expired.";

    const Phase before = phase_;
    if (action.kind == ActionKind::Place) {
        if (const auto error = placementError(action.cell); !error.empty())
            return error;
        if (phase_ == Phase::Play) {
            MoveUndo undo;
            position_.play(action.cell, undo);
        } else {
            position_.board.set(action.cell, placingStone());
            if (phase_ == Phase::FirstStones && position_.board.count() == 3)
                phase_ = Phase::SecondChoice;
            else if (phase_ == Phase::ExtraStones && position_.board.count() == 5)
                phase_ = Phase::FirstChoice;
        }
        lastMove_ = action.cell;
    } else if (action.kind == ActionKind::TakeBlack || action.kind == ActionKind::TakeWhite) {
        if (phase_ != Phase::FirstChoice && phase_ != Phase::SecondChoice)
            return "There is no color choice at this stage.";
        blackSeat_ = action.kind == ActionKind::TakeBlack ? actor : 1 - actor;
        phase_ = Phase::Play;
        position_.turn = Stone::White;
    } else if (action.kind == ActionKind::AddStones) {
        if (phase_ != Phase::SecondChoice || settings_.opening != Opening::Swap2)
            return "Only Swap2 allows two additional opening stones.";
        phase_ = Phase::ExtraStones;
    } else {
        return "Invalid game action.";
    }

    if (timed()) {
        remaining_[actor] -= milliseconds;
        const bool endOfTurn = action.kind != ActionKind::AddStones &&
            (before == Phase::Play || before != phase_);
        if (endOfTurn && settings_.time == TimeControl::TenPlusFive)
            remaining_[actor] += 5000;
    }
    events_[eventCount_++] = {action, timed() ? milliseconds : 0};
    return {};
}

std::bitset<area> Session::allowedPlacements() const {
    std::bitset<area> allowed;
    for (Cell cell = 0; cell < area; ++cell)
        if (placementError(cell).empty())
            allowed.set(cell);
    return allowed;
}

Session Session::replay(int count) const {
    Session frame(settings_);
    for (int i = 0; i < std::min(count, eventCount_); ++i)
        frame.apply(events_[i].action, events_[i].milliseconds);
    return frame;
}

Decision computerDecision(const Session& session, int budgetMs, std::stop_token stop) {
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
