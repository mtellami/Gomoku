#include "game.hpp"

#include <algorithm>
#include <bit>

namespace gomoku {
namespace {

using Bits = std::uint32_t;
constexpr std::array<int, 4> rowStep{0, 1, 1, 1};
constexpr std::array<int, 4> colStep{1, 0, 1, -1};

struct LineRef {
    int line;
    int bit;
};

constexpr std::uint64_t mix(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

struct LineTactics {
    std::uint8_t threes = 0;
    bool four = false;
    bool two = false;
};

constexpr Bits packAroundCenter(Bits mask) {
    return (mask & 15U) | ((mask >> 1) & 240U);
}

struct Geometry {
    std::array<std::array<LineRef, 4>, area> refs{};
    std::array<Bits, lineCount> masks{};
    std::array<std::array<std::uint64_t, area>, 2> keys{};
    std::array<int, 256> ternary{};
    std::array<LineTactics, 6561> tactics{};

    Geometry() {
        for (Bits mask = 1; mask < ternary.size(); ++mask) {
            constexpr std::array<int, 8> powers{1, 3, 9, 27, 81, 243, 729, 2187};
            ternary[mask] = ternary[mask & (mask - 1)] + powers[std::countr_zero(mask)];
        }
        for (int index = 0; index < static_cast<int>(tactics.size()); ++index) {
            int digits = index;
            Bits own = 1U << 4;
            Bits empty = 0;
            for (int bit = 0; bit < 9; ++bit) {
                if (bit == 4)
                    continue;
                if (digits % 3 == 1)
                    own |= 1U << bit;
                else if (digits % 3 == 2)
                    empty |= 1U << bit;
                digits /= 3;
            }
            const Bits available = own | empty;
            LineTactics& result = tactics[index];
            for (int start = 0; start <= 4; ++start) {
                const Bits window = Bits{31} << start;
                if ((available & window) != window)
                    continue;
                const int stones = std::popcount(own & window);
                result.four |= stones == 4;
                result.two |= stones == 2;
            }
            // Count each distinct set of three once, even if either end can extend it.
            Bits previous = 0;
            for (int start = 0; start < 4; ++start) {
                const Bits ends = (Bits{1} << start) | (Bits{1} << (start + 5));
                const Bits middle = Bits{15} << (start + 1);
                const Bits triple = own & middle;
                if ((empty & ends) == ends && (available & middle) == middle &&
                    std::popcount(triple) == 3 && triple != previous) {
                    ++result.threes;
                    previous = triple;
                }
            }
        }
        for (int row = 0; row < side; ++row) {
            for (int col = 0; col < side; ++col) {
                const Cell cell = row * side + col;
                refs[cell] = {{
                    {row, col},
                    {side + col, row},
                    {2 * side + row - col + side - 1, std::min(row, col)},
                    {4 * side - 1 + row + col, std::min(row, side - 1 - col)},
                }};
                for (auto [line, bit] : refs[cell])
                    masks[line] |= Bits{1} << bit;
                keys[0][cell] = mix(cell);
                keys[1][cell] = mix(area + cell);
            }
        }
    }
    const LineTactics& around(Bits own, Bits empty, int bit) const {
        const Bits nearbyOwn = packAroundCenter((own << 4) >> bit);
        const Bits nearbyEmpty = packAroundCenter((empty << 4) >> bit);
        return tactics[ternary[nearbyOwn] + 2 * ternary[nearbyEmpty]];
    }

};

const Geometry& geometry() {
    static const Geometry data;
    return data;
}

Bits consecutive(Bits bits, int length) {
    Bits starts = bits;
    for (int shift = 1; shift < length; ++shift)
        starts &= bits >> shift;
    return starts;
}

Bits finishingMoves(Bits own, Bits empty) {
    const Bits two = own & (own >> 1);
    const Bits three = two & (own >> 2);
    const Bits four = three & (own >> 3);
    return empty & ((four >> 1) | ((own << 1) & (three >> 1)) |
        ((two << 2) & (two >> 1)) | ((three << 3) & (own >> 1)) | (four << 4));
}

int captureRays(Bits own, Bits enemy, Bits empty) {
    const Bits pair = enemy & (enemy >> 1);
    return std::popcount(empty & (pair >> 1) & (own >> 3)) +
        std::popcount(empty & (pair << 2) & (own << 3));
}

int lineScore(Bits own, Bits enemy, Bits valid) {
    const Bits empty = valid & ~(own | enemy);
    const Bits two = own & (own >> 1);
    const Bits three = two & (own >> 2);
    const Bits four = three & (own >> 3);
    const Bits before = empty << 1;
    const Bits brokenThree = (own & (own >> 3)) & ((own >> 1) ^ (own >> 2))
        & ((empty >> 1) | (empty >> 2)) & before & (empty >> 4);
    const Bits brokenFour = (own & (own >> 4)) &
        (((empty >> 1) & (own >> 2) & (own >> 3)) |
         ((own >> 1) & (empty >> 2) & (own >> 3)) |
         ((own >> 1) & (own >> 2) & (empty >> 3)));
    return 1800 * std::popcount(four & before & (empty >> 4))
        + 220 * std::popcount(four & (before | (empty >> 4)))
        + 180 * std::popcount(brokenFour)
        + 95 * std::popcount(three & before & (empty >> 3))
        + 75 * std::popcount(brokenThree)
        + 11 * std::popcount(two & before & (empty >> 2))
        + 4 * std::popcount(two & (before | (empty >> 2)));
}

} // namespace

void Board::set(Cell cell, Stone stone) {
    const auto& data = geometry();
    const Stone previous = cells_[cell];
    if (previous == stone)
        return;
    cells_[cell] = stone;
    const int delta = (stone != Stone::Empty) - (previous != Stone::Empty);
    count_ += delta;
    if (previous != Stone::Empty)
        key_ ^= data.keys[color(previous)][cell];
    if (stone != Stone::Empty)
        key_ ^= data.keys[color(stone)][cell];

    for (auto [line, bit] : data.refs[cell]) {
        const Bits mask = Bits{1} << bit;
        if (previous != Stone::Empty)
            lines_[color(previous)][line] &= ~mask;
        if (stone != Stone::Empty)
            lines_[color(stone)][line] |= mask;
        const Bits black = lines_[0][line];
        const Bits white = lines_[1][line];
        const Bits valid = data.masks[line];
        const int score = lineScore(black, white, valid) - lineScore(white, black, valid);
        score_ += score - scores_[line];
        scores_[line] = score;
        const Bits empty = valid & ~(black | white);
        for (int c = 0; c < 2; ++c) {
            const Bits own = lines_[c][line];
            const Bits enemy = lines_[1 - c][line];
            const Bits finishes = finishingMoves(own, empty);
            const int captures = captureRays(own, enemy, empty);
            finishes_[c] += std::popcount(finishes) - std::popcount(finishing_[c][line]);
            finishing_[c][line] = finishes;
            rays_[c] += captures - captureRays_[c][line];
            captureRays_[c][line] = captures;
        }
    }

    const int row = cell / side;
    const int col = cell % side;
    for (int r = std::max(0, row - 2); r <= std::min(side - 1, row + 2); ++r)
        for (int c = std::max(0, col - 2); c <= std::min(side - 1, col + 2); ++c)
            nearby_[r * side + c] = static_cast<std::uint8_t>(nearby_[r * side + c] + delta);
}

Captures Board::capturesAt(Cell cell, Stone stone) const {
    Captures captures;
    const auto& refs = geometry().refs[cell];
    for (int axis = 0; axis < 4; ++axis) {
        const auto [line, bit] = refs[axis];
        const Bits own = lines_[color(stone)][line];
        const Bits enemy = lines_[color(other(stone))][line];
        for (int direction : {-1, 1}) {
            const int end = bit + 3 * direction;
            if (end < 0 || end >= side || !(own & (Bits{1} << end)))
                continue;
            const Bits pair = (Bits{1} << (bit + direction)) | (Bits{1} << (bit + 2 * direction));
            if ((enemy & pair) != pair)
                continue;
            const int step = direction * (rowStep[axis] * side + colStep[axis]);
            captures.cells[captures.count++] = cell + step;
            captures.cells[captures.count++] = cell + 2 * step;
        }
    }
    return captures;
}

Pattern Board::patternAt(Cell cell, Stone stone) const {
    Pattern pattern;
    const auto& data = geometry();
    for (auto [line, bit] : data.refs[cell]) {
        const Bits empty = data.masks[line] & ~(lines_[0][line] | lines_[1][line]);
        const LineTactics& tactics = data.around(lines_[color(stone)][line], empty, bit);
        pattern.five |= (finishing_[color(stone)][line] & (Bits{1} << bit)) != 0;
        pattern.fours += tactics.four;
        pattern.twos += tactics.two;
        pattern.threes += tactics.threes;
    }
    return pattern;
}

int Board::freeThrees(Cell cell, Stone stone) const {
    const auto& data = geometry();
    int count = 0;
    for (auto [line, bit] : data.refs[cell]) {
        const Bits empty = data.masks[line] & ~(lines_[0][line] | lines_[1][line]);
        count += data.around(lines_[color(stone)][line], empty, bit).threes;
    }
    return count;
}

bool Board::makesFive(Cell cell, Stone stone) const {
    for (auto [line, bit] : geometry().refs[cell])
        if (finishing_[color(stone)][line] & (Bits{1} << bit))
            return true;
    return false;
}

bool Board::mightWinNext(Stone stone, int neededCaptures) const {
    return finishes_[color(stone)] != 0 || 2 * rays_[color(stone)] >= neededCaptures;
}

bool Board::hasFive(Stone stone) const {
    for (Bits line : lines_[color(stone)])
        if (consecutive(line, 5))
            return true;
    return false;
}

int Board::evaluation(Stone stone) const {
    return stone == Stone::Black ? score_ : -score_;
}

Error Position::legal(Cell cell) const {
    if (outcome != Outcome::Playing)
        return Error::Finished;
    if (!validCell(cell))
        return Error::Outside;
    if (board.at(cell) != Stone::Empty)
        return Error::Occupied;
    if (rules.doubleThree && board.neighbors(cell) >= 2 &&
        (!rules.captures || board.capturesAt(cell, turn).count == 0) &&
        board.freeThrees(cell, turn) >= 2)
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
    return board.key() ^ mix(area * 2 + static_cast<int>(turn) +
        4 * static_cast<int>(pending) + 16 * captured[0] + 256 * captured[1]);
}

} // namespace gomoku
