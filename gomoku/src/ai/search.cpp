#include "ai/search.hpp"

#include "core/pro_opening.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <vector>

namespace gomoku {

int evaluate(const Position& position, Stone perspective) {
    const int captured = position.captured[color(perspective)];
    const int lost = position.captured[color(other(perspective))];
    int score = position.board.evaluation(perspective) + 36 * (captured - lost);
    if (position.rules.captures) {
        score += 48 * (position.board.captureOptions(perspective) -
                       position.board.captureOptions(other(perspective)));
        score += (captured >= 8 ? 160 : 0) - (lost >= 8 ? 160 : 0);
    }
    if (position.pending != Stone::Empty)
        score += position.pending == perspective ? 550 : -550;
    return score;
}

namespace {

using Clock = std::chrono::steady_clock;
constexpr int mate = 1000000;
constexpr std::size_t tableSize = std::size_t{1} << 16;

enum class Bound : std::uint8_t { Empty, Exact, Lower, Upper };

struct Entry {
    std::uint64_t key = 0;
    int score = 0;
    Cell move = -1;
    int depth = 0;
    Bound bound = Bound::Empty;
};

struct Candidate {
    Cell cell;
    int priority;
    bool finish;
};

struct Candidates {
    std::array<Candidate, area> moves{};
    int count = 0;
};

int mateFromTable(int score, int ply) {
    if (score > mate / 2)
        return score - ply;
    if (score < -mate / 2)
        return score + ply;
    return score;
}

int mateToTable(int score, int ply) { return mateFromTable(score, -ply); }

class Search {
  public:
    Search(const SearchOptions& options, const std::stop_token& stop)
        : options_(options), stop_(stop), table_(options.memory), deadline_(started_ + options.budget) {}

    SearchResult run(Position& position) {
        SearchResult result;
        for (Cell cell = 0; cell < area; ++cell) {
            if (stageAllows(cell, 0) && position.legal(cell) == Error::None) {
                result.move = cell;
                break;
            }
        }
        if (result.move < 0)
            return result;
        if (!expired()) {
            try {
                table_.resize(tableSize);
                result.tableAvailable = true;
            } catch (const std::bad_alloc&) {
                // The search can continue with bounded stack storage alone.
                result.tableAvailable = false;
            }
        }

        if (!expired()) {
            const Candidates ranked = candidates(position, -1, 0);
            if (ranked.count)
                result.move = ranked.moves[0].cell;
        }
        for (int depth = 1; depth <= std::clamp(options_.depth, 1, maxDepth); ++depth) {
            if (expired())
                break;
            Cell chosen = result.move;
            const int score = negamax(position, depth, -mate, mate, 0, chosen);
            if (aborted_)
                break;
            result.move = chosen;
            result.score = score;
            result.depth = depth;
            fillVariation(position, result);
            if (std::abs(score) > mate / 2)
                break;
        }

        result.nodes = nodes_;
        result.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started_);
        return result;
    }

  private:
    const SearchOptions& options_;
    std::stop_token stop_;
    std::pmr::vector<Entry> table_;
    const Clock::time_point started_ = Clock::now();
    const Clock::time_point deadline_;
    std::uint64_t nodes_ = 0;
    bool aborted_ = false;

    bool expired() {
        aborted_ |= stop_.stop_requested() || Clock::now() >= deadline_;
        return aborted_;
    }

    int openingStage(int ply) const { return options_.proPlacements < 0 ? -1 : options_.proPlacements + ply; }

    bool stageAllows(Cell cell, int ply) const { return proAllows(cell, openingStage(ply)); }

    std::uint64_t lookupKey(const Position& position, int ply) const {
        constexpr std::array<std::uint64_t, 3> openingKeys{
            0x03ff52c2d207f173ULL,
            0x93ddf5c0c344dcadULL,
            0xc19d0aa3cacbf38dULL,
        };
        const int stage = openingStage(ply);
        return stage >= 0 && stage < 3 ? position.key() ^ openingKeys[stage] : position.key();
    }

    Entry* entry(std::uint64_t key) {
        if (table_.empty())
            return nullptr;
        return &table_[key & (tableSize - 1)];
    }

    bool possibleWin(const Position& position, Cell cell, Stone stone) const {
        const int required = 10 - position.captured[color(stone)];
        return position.board.makesFive(cell, stone) ||
               (position.rules.captures && position.board.neighbors(cell) >= required &&
                position.board.capturesAt(cell, stone).count >= required);
    }

    bool hasImmediateWin(Position& position, int ply) {
        const Stone mover = position.turn;
        const int needed = position.rules.captures ? 10 - position.captured[color(mover)] : area;
        if (!position.board.mightWinNext(mover, needed))
            return false;
        for (Cell cell = 0; cell < area; ++cell) {
            if (!stageAllows(cell, ply) || position.board.at(cell) != Stone::Empty ||
                position.board.neighbors(cell) < 2 || !possibleWin(position, cell, mover))
                continue;
            MoveUndo undo;
            if (position.play(cell, undo) != Error::None)
                continue;
            const bool wins = position.outcome == winner(mover);
            position.unplay(undo);
            if (wins)
                return true;
        }
        return false;
    }

    Candidates candidates(Position& position, Cell preferred, int ply) {
        Candidates list;
        const Stone mover = position.turn;
        const Stone enemy = other(mover);
        const Board& board = position.board;

        for (Cell cell = 0; cell < area; ++cell) {
            if (board.at(cell) != Stone::Empty || !stageAllows(cell, ply))
                continue;
            if (!board.neighbors(cell) && board.count() && openingStage(ply) != 2)
                continue;
            const int row = cell / side;
            const int col = cell % side;
            const Pattern attack = board.patternAt(cell, mover);
            const Pattern defense = board.patternAt(cell, enemy);
            const int takes = position.rules.captures ? board.capturesAt(cell, mover).count : 0;
            const int gives = position.rules.captures ? board.capturesAt(cell, enemy).count : 0;
            if (position.rules.doubleThree && takes == 0 && attack.threes >= 2)
                continue;
            if (board.count() == 0 && cell != center)
                continue;

            int score = 8 * board.neighbors(cell) - std::abs(row - side / 2) - std::abs(col - side / 2);
            score += (attack.five ? 240000 : 0) + (defense.five ? 180000 : 0);
            score += 3000 * attack.fours + 2600 * defense.fours;
            score += 460 * attack.threes + 410 * defense.threes;
            score += 16 * attack.twos + 12 * defense.twos;
            score += 550 * takes + 400 * gives;
            const bool captureWin = takes && position.captured[color(mover)] + takes >= 10;
            const bool captureLoss = gives && position.captured[color(enemy)] + gives >= 10;
            if (captureWin)
                score += 250000;
            if (captureLoss)
                score += 190000;
            if (cell == preferred)
                score += 1000000;
            list.moves[list.count++] = {cell, score,
                                        attack.five || defense.five || captureWin || captureLoss};
        }

        if (list.count == 0) {
            for (Cell cell = 0; cell < area; ++cell) {
                if (stageAllows(cell, ply) && position.legal(cell) == Error::None)
                    list.moves[list.count++] = {cell, 0, false};
            }
        }
        std::sort(list.moves.begin(), list.moves.begin() + list.count,
                  [](const Candidate& first, const Candidate& second) {
                      return first.priority == second.priority ? first.cell < second.cell
                                                               : first.priority > second.priority;
                  });
        return list;
    }

    int negamax(Position& position, int depth, int alpha, int beta, int ply, Cell& bestMove) {
        ++nodes_;
        if (nodes_ % 16 == 0 && expired())
            return 0;
        if (position.outcome != Outcome::Playing) {
            if (position.outcome == Outcome::Draw)
                return 0;
            return position.outcome == winner(position.turn) ? mate - ply : ply - mate;
        }
        if (depth == 0) {
            if (hasImmediateWin(position, ply))
                return mate - ply - 1;
            return evaluate(position, position.turn);
        }

        const int originalAlpha = alpha;
        const std::uint64_t key = lookupKey(position, ply);
        Entry* cached = entry(key);
        Cell preferred = ply == 0 ? bestMove : -1;
        if (cached && cached->key == key && cached->bound != Bound::Empty) {
            preferred = cached->move;
            if (ply != 0 && cached->depth >= depth) {
                const int score = mateFromTable(cached->score, ply);
                if (cached->bound == Bound::Exact || (cached->bound == Bound::Lower && score >= beta) ||
                    (cached->bound == Bound::Upper && score <= alpha))
                    return score;
            }
        }

        const Stone mover = position.turn;
        const bool pending = position.pending != Stone::Empty;
        const Candidates list = candidates(position, preferred, ply);
        if (list.count == 0)
            return 0;

        bool threatened = pending;
        if (!threatened && position.board.count() >= 4) {
            position.turn = other(mover);
            threatened = hasImmediateWin(position, ply + 1);
            position.turn = mover;
        }

        const int quietLimit = ply == 0 ? 14 : (ply < 3 ? 7 : 3);
        int quiet = 0;
        int best = -mate;
        Cell chosen = list.moves[0].cell;
        bool searched = false;
        for (int i = 0; i < list.count; ++i) {
            const Candidate& candidate = list.moves[i];
            const Cell cell = candidate.cell;
            const bool possibleFinish = candidate.finish;
            if (!threatened && !possibleFinish && quiet >= quietLimit)
                continue;
            if (i % 32 == 0 && expired())
                return 0;

            MoveUndo undo;
            if (position.play(cell, undo) != Error::None)
                continue;
            if (!possibleFinish)
                ++quiet;
            if (threatened && !pending && position.outcome == Outcome::Playing &&
                hasImmediateWin(position, ply + 1)) {
                position.unplay(undo);
                continue;
            }
            if (threatened && position.outcome == winner(other(mover))) {
                position.unplay(undo);
                continue;
            }

            Cell next = -1;
            int score;
            if (searched && depth > 1) {
                score = -negamax(position, depth - 1, -alpha - 1, -alpha, ply + 1, next);
                if (!aborted_ && score > alpha && score < beta)
                    score = -negamax(position, depth - 1, -beta, -alpha, ply + 1, next);
            } else {
                score = -negamax(position, depth - 1, -beta, -alpha, ply + 1, next);
            }
            position.unplay(undo);
            if (aborted_)
                return 0;
            if (score > best) {
                best = score;
                chosen = cell;
            }
            searched = true;
            alpha = std::max(alpha, score);
            if (alpha >= beta)
                break;
        }

        if (!searched)
            best = threatened ? ply + (pending ? 1 : 2) - mate : 0;
        bestMove = chosen;
        if (cached) {
            const Bound bound =
                best <= originalAlpha ? Bound::Upper : (best >= beta ? Bound::Lower : Bound::Exact);
            *cached = {key, mateToTable(best, ply), chosen, depth, bound};
        }
        return best;
    }

    void fillVariation(Position position, SearchResult& result) {
        result.variationLength = 0;
        Cell move = result.move;
        while (move >= 0 && result.variationLength < result.depth) {
            MoveUndo undo;
            if (position.play(move, undo) != Error::None)
                break;
            result.variation[result.variationLength++] = move;
            const auto key = lookupKey(position, result.variationLength);
            const Entry* next = entry(key);
            if (!next || next->key != key || next->bound == Bound::Empty || !validCell(next->move) ||
                !stageAllows(next->move, result.variationLength))
                break;
            move = next->move;
        }
    }
};

} // namespace

SearchResult findMove(Position position, const SearchOptions& options, const std::stop_token& stop) {
    return Search(options, stop).run(position);
}

} // namespace gomoku
