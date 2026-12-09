#include "ai/computer_player.hpp"
#include "ai/search.hpp"
#include "core/position.hpp"
#include "core/session.hpp"

#include <cstdlib>
#include <iostream>
#include <random>
#include <string_view>

using namespace gomoku;
using namespace std::chrono_literals;

namespace {

#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition)) {                                                                                  \
            std::cerr << __FILE__ << ':' << __LINE__ << ": " << #condition << '\n';                          \
            std::exit(1);                                                                                    \
        }                                                                                                    \
    } while (false)

Cell at(int row, int column) { return row * side + column; }

void stones(Position& position, Stone stone, std::initializer_list<Cell> cells) {
    for (Cell cell : cells)
        position.board.set(cell, stone);
}

void place(Position& position, Cell cell) {
    MoveUndo ignored;
    CHECK(position.play(cell, ignored) == Error::None);
}

void action(Session& session, ActionKind kind, Cell cell = -1, int elapsed = 0) {
    CHECK(session.apply({kind, cell}, elapsed).empty());
}

void captureRules() {
    Position diagonal;
    stones(diagonal, Stone::Black, {at(3, 3)});
    stones(diagonal, Stone::White, {at(4, 4), at(5, 5)});
    const auto key = diagonal.key();
    const int score = evaluate(diagonal, Stone::Black);
    MoveUndo undo;
    CHECK(diagonal.play(at(6, 6), undo) == Error::None);
    CHECK(undo.removed.count == 2);
    CHECK(diagonal.captured[0] == 2);
    CHECK(diagonal.board.at(at(4, 4)) == Stone::Empty);
    CHECK(diagonal.legal(at(4, 4)) == Error::None);
    diagonal.unplay(undo);
    CHECK(diagonal.key() == key);
    CHECK(evaluate(diagonal, Stone::Black) == score);
    CHECK(diagonal.board.at(at(5, 5)) == Stone::White);

    Position entering;
    stones(entering, Stone::White, {at(9, 5), at(9, 8)});
    stones(entering, Stone::Black, {at(9, 6)});
    place(entering, at(9, 7));
    CHECK(entering.board.at(at(9, 7)) == Stone::Black);
    CHECK(entering.captured[1] == 0);

    Position simultaneous;
    stones(simultaneous, Stone::Black, {at(9, 6), at(12, 9)});
    stones(simultaneous, Stone::White, {at(9, 7), at(9, 8), at(10, 9), at(11, 9)});
    simultaneous.captured[0] = 6;
    place(simultaneous, center);
    CHECK(simultaneous.captured[0] == 10);
    CHECK(simultaneous.outcome == Outcome::BlackWins);

    Position triples;
    stones(triples, Stone::Black, {at(9, 5)});
    stones(triples, Stone::White, {at(9, 6), at(9, 7), at(9, 8)});
    place(triples, center);
    CHECK(triples.captured[0] == 0);

    Position disabled;
    disabled.rules = {false, false, true};
    stones(disabled, Stone::Black, {at(9, 6)});
    stones(disabled, Stone::White, {at(9, 7), at(9, 8)});
    place(disabled, center);
    CHECK(disabled.board.at(at(9, 8)) == Stone::White);
    CHECK(disabled.captured[0] == 0);
}

void doubleThreeRules() {
    Position position;
    stones(position, Stone::Black, {at(7, 7), at(8, 8), at(9, 10), at(9, 11)});
    CHECK(position.board.freeThrees(center, Stone::Black) == 2);
    CHECK(position.legal(center) == Error::DoubleThree);
    const auto key = position.key();
    MoveUndo undo;
    CHECK(position.play(center, undo) == Error::DoubleThree);
    CHECK(position.key() == key);

    Position blocked = position;
    stones(blocked, Stone::White, {at(9, 8)});
    CHECK(blocked.legal(center) == Error::None);

    Position exception = position;
    stones(exception, Stone::White, {at(7, 9), at(8, 9)});
    stones(exception, Stone::Black, {at(6, 9)});
    CHECK(exception.board.freeThrees(center, Stone::Black) == 2);
    place(exception, center);
    CHECK(exception.captured[0] == 2);

    Position broken;
    stones(broken, Stone::White, {at(9, 11), at(9, 12), at(10, 9), at(11, 9)});
    broken.turn = Stone::White;
    CHECK(broken.legal(center) == Error::DoubleThree);
    broken.rules.doubleThree = false;
    CHECK(broken.legal(center) == Error::None);

    Position edge;
    stones(edge, Stone::Black, {at(0, 1), at(0, 2)});
    CHECK(edge.board.freeThrees(at(0, 0), Stone::Black) == 0);
}

Position vulnerableFive() {
    Position position;
    stones(position, Stone::Black, {at(9, 5), at(9, 6), at(9, 7), at(9, 8), at(8, 7)});
    stones(position, Stone::White, {at(7, 7)});
    return position;
}

void endgameRules() {
    Position overline;
    stones(overline, Stone::Black, {at(9, 5), at(9, 6), at(9, 7), at(9, 8), at(9, 10)});
    place(overline, center);
    CHECK(overline.outcome == Outcome::BlackWins);
    CHECK(overline.legal(at(2, 2)) == Error::Finished);

    Position position = vulnerableFive();
    place(position, center);
    CHECK(position.outcome == Outcome::Playing);
    CHECK(position.pending == Stone::Black);

    Position missed = position;
    place(missed, at(0, 0));
    CHECK(missed.outcome == Outcome::BlackWins);
    place(position, at(10, 7));
    CHECK(position.outcome == Outcome::Playing);
    CHECK(position.pending == Stone::Empty);
    CHECK(position.captured[1] == 2);

    Position crossing = vulnerableFive();
    stones(crossing, Stone::Black, {at(5, 9), at(6, 9), at(7, 9), at(8, 9)});
    place(crossing, center);
    CHECK(crossing.outcome == Outcome::BlackWins);

    Position tenth;
    stones(tenth, Stone::Black, {at(9, 5), at(9, 6), at(9, 7), at(9, 8), at(1, 2), at(1, 3)});
    stones(tenth, Stone::White, {at(1, 1)});
    tenth.captured[1] = 8;
    place(tenth, center);
    CHECK(tenth.pending == Stone::Black);
    place(tenth, at(1, 4));
    CHECK(tenth.outcome == Outcome::WhiteWins);
    CHECK(tenth.board.hasFive(Stone::Black));

    Position immediate = vulnerableFive();
    immediate.rules.endgameCapture = false;
    place(immediate, center);
    CHECK(immediate.outcome == Outcome::BlackWins);

    Position draw;
    // This tiling has only short same-color runs on every axis.
    for (int row = 0; row < side; ++row) {
        for (int col = 0; col < side; ++col) {
            const Cell cell = at(row, col);
            if (cell != center)
                draw.board.set(cell, (row + 2 * col) % 4 < 2 ? Stone::Black : Stone::White);
        }
    }
    draw.rules = {false, false, false};
    draw.turn = Stone::White;
    place(draw, center);
    CHECK(draw.outcome == Outcome::Draw);
}

void lineCacheMatchesBoard() {
    Position position;
    // Reuse the same board sequence so cache failures can be reproduced.
    std::mt19937 generator(333); // NOLINT(bugprone-random-generator-seed)
    for (int sample = 0; sample < 400; ++sample) {
        const auto changed = static_cast<Cell>(generator() % area);
        position.board.set(changed, static_cast<Stone>(generator() % 3));
        for (int probe = 0; probe < 8; ++probe) {
            const auto cell = static_cast<Cell>(generator() % area);
            if (position.board.at(cell) != Stone::Empty)
                continue;
            for (Stone color : {Stone::Black, Stone::White}) {
                bool expected = false;
                for (auto [dr, dc] : {std::pair{0, 1}, {1, 0}, {1, 1}, {1, -1}}) {
                    int count = 1;
                    for (int sign : {-1, 1}) {
                        int row = cell / side + sign * dr;
                        int col = cell % side + sign * dc;
                        while (onBoard(row, col) && position.board.at(at(row, col)) == color) {
                            ++count;
                            row += sign * dr;
                            col += sign * dc;
                        }
                    }
                    expected |= count >= 5;
                }
                CHECK(position.board.makesFive(cell, color) == expected);
            }
        }
    }
}

void openingsAndClocks() {
    Settings settings;
    settings.mode = Mode::Hotseat;
    settings.opening = Opening::Pro;
    Session pro(settings);
    CHECK(!pro.placementError(center + 1).empty());
    action(pro, ActionKind::Place, center);
    action(pro, ActionKind::Place, at(0, 0));
    CHECK(!pro.placementError(at(11, 11)).empty());
    CHECK(pro.placementError(at(12, 12)).empty());
    const auto choice = computerDecision(pro, 12);
    CHECK(pro.placementError(choice.action.cell).empty());
    action(pro, ActionKind::Place, at(12, 12));

    settings.opening = Opening::Swap;
    for (ActionKind decision : {ActionKind::TakeBlack, ActionKind::TakeWhite}) {
        Session swap(settings);
        action(swap, ActionKind::Place, center);
        action(swap, ActionKind::Place, center + 1);
        action(swap, ActionKind::Place, center + side);
        CHECK(swap.activeSeat() == 1);
        CHECK(swap.phase() == Phase::SecondChoice);
        CHECK(!swap.apply({ActionKind::AddStones}, 0).empty());
        action(swap, decision);
        CHECK(swap.placingStone() == Stone::White);
        CHECK(swap.activeSeat() == (decision == ActionKind::TakeWhite ? 1 : 0));
    }

    settings.opening = Opening::Swap2;
    settings.time = TimeControl::TenPlusFive;
    Session swap2(settings);
    action(swap2, ActionKind::Place, center, 1100);
    action(swap2, ActionKind::Place, center + 1, 900);
    action(swap2, ActionKind::Place, center + side, 1000);
    CHECK(swap2.remaining(0) == 602000);
    action(swap2, ActionKind::AddStones, -1, 1800);
    CHECK(swap2.placingStone() == Stone::White);
    action(swap2, ActionKind::Place, center - 1, 1200);
    CHECK(swap2.placingStone() == Stone::Black);
    action(swap2, ActionKind::Place, center - side, 2000);
    CHECK(swap2.remaining(1) == 600000);
    CHECK(swap2.phase() == Phase::FirstChoice);
    action(swap2, ActionKind::TakeWhite, -1, 1000);
    CHECK(swap2.seat(Stone::White) == 0);
    CHECK(swap2.remaining(0) == 606000);
    const auto frame = swap2.replay(4);
    CHECK(frame.phase() == Phase::ExtraStones);
    CHECK(frame.position().board.count() == 3);
    CHECK(!swap2.apply({ActionKind::Timeout}, 605999).empty());
    action(swap2, ActionKind::Timeout, -1, 606000);
    CHECK(swap2.finished());
    CHECK(swap2.winningSeat() == 1);

    for (auto opening : {Opening::Swap, Opening::Swap2}) {
        settings.opening = opening;
        Session ai(settings);
        for (int steps = 0; ai.phase() != Phase::Play && steps < 8; ++steps) {
            const auto decision = computerDecision(ai, 4);
            CHECK(ai.apply(decision.action, 0).empty());
        }
        CHECK(ai.phase() == Phase::Play);
        CHECK(ai.position().turn == Stone::White);
    }
}

void searchTactics() {
    Position attack;
    stones(attack, Stone::Black, {at(9, 5), at(9, 6), at(9, 7), at(9, 8)});
    SearchOptions options;
    options.depth = 4;
    const auto winning = findMove(attack, options);
    CHECK(winning.score > 900000);
    place(attack, winning.move);
    CHECK(attack.outcome == Outcome::BlackWins);

    Position defense;
    stones(defense, Stone::White, {at(9, 5), at(9, 6), at(9, 7), at(9, 8)});
    stones(defense, Stone::Black, {at(9, 4), at(0, 0)});
    CHECK(findMove(defense, options).move == center);

    Position endgame = vulnerableFive();
    place(endgame, center);
    CHECK(findMove(endgame, options).move == at(10, 7));

    Position capture;
    stones(capture, Stone::Black, {at(9, 6), at(12, 9)});
    stones(capture, Stone::White, {at(9, 7), at(9, 8), at(10, 9), at(11, 9)});
    capture.captured[0] = 6;
    CHECK(findMove(capture, options).move == center);

    options.memory = std::pmr::null_memory_resource();
    const auto noMemory = findMove(defense, options);
    CHECK(noMemory.move == center);
    CHECK(!noMemory.tableAvailable);
    CHECK(noMemory.depth > 0);
    options.budget = 0ms;
    const auto fallback = findMove(defense, options);
    CHECK(defense.legal(fallback.move) == Error::None);
    CHECK(fallback.depth == 0);

    std::stop_source stop;
    stop.request_stop();
    CHECK(findMove(defense, {}, stop.get_token()).depth == 0);
}

void benchmark() {
    struct Fixture {
        std::string_view name;
        Position position;
        Cell expected = -1;
        bool reachesDepthTarget = false;
    };
    Fixture empty{"empty", Position{}, center, true};
    Fixture corner{"first stone on edge", Position{}, -1, true};
    place(corner.position, at(0, 0));
    Fixture early{"first stone at center", Position{}};
    place(early.position, center);
    Fixture opening{"developed opening", Position{}, -1, true};
    for (Cell move : {center, at(8, 10), at(10, 9), at(10, 8), at(9, 8), at(9, 10)})
        place(opening.position, move);
    Fixture middle{"contested midgame", opening.position};
    for (Cell move : {at(8, 8), at(8, 9), at(10, 10), at(7, 9), at(7, 10), at(7, 8)})
        place(middle.position, move);
    Fixture defense{"forced line block", Position{}, center};
    stones(defense.position, Stone::White, {at(9, 5), at(9, 6), at(9, 7), at(9, 8)});
    stones(defense.position, Stone::Black, {at(9, 4), at(0, 0)});
    Fixture endgame{"capture to survive", vulnerableFive(), at(10, 7)};
    place(endgame.position, center);
    Fixture capture{"capture to win", Position{}, center};
    stones(capture.position, Stone::Black, {at(9, 6), at(12, 9)});
    stones(capture.position, Stone::White, {at(9, 7), at(9, 8), at(10, 9), at(11, 9)});
    capture.position.captured[0] = 6;
    Fixture five{"win by alignment", Position{}};
    stones(five.position, Stone::Black, {at(9, 5), at(9, 6), at(9, 7), at(9, 8)});

    double elapsed = 0;
    int samples = 0;
    int depthTen = 0;
    for (const Fixture& fixture : {empty, corner, early, opening, middle, defense, endgame, capture, five}) {
        const auto start = std::chrono::steady_clock::now();
        const auto result = findMove(fixture.position);
        const double ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        CHECK(fixture.position.legal(result.move) == Error::None);
        CHECK(fixture.expected < 0 || result.move == fixture.expected);
        const int row = result.move / side;
        const char column = static_cast<char>('A' + result.move % side);
        std::cout << fixture.name << ": " << column << side - row << ", " << ms << " ms, depth "
                  << result.depth << ", " << result.nodes << " nodes, score " << result.score << '\n';
        depthTen += fixture.reachesDepthTarget && result.depth == maxDepth;
        elapsed += ms;
        ++samples;
    }
    std::cout << "Mean: " << elapsed / samples << " ms across " << samples
              << " positions; depth 10 achieved in " << depthTen << " target positions.\n";
    CHECK(depthTen >= 2);
    CHECK(elapsed / samples < 500.0);
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--benchmark") {
        benchmark();
        return 0;
    }
    captureRules();
    doubleThreeRules();
    endgameRules();
    lineCacheMatchesBoard();
    openingsAndClocks();
    searchTactics();
    std::cout << "Rules, search, openings and clocks passed.\n";
}
