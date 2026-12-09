#pragma once

#include "core/position.hpp"

#include <array>
#include <bitset>
#include <cstdint>
#include <string_view>

namespace gomoku {

enum class Mode : std::uint8_t { Computer, Hotseat, Spectator };
enum class Opening : std::uint8_t { Standard, Pro, Swap, Swap2 };
enum class Phase : std::uint8_t { Play, FirstStones, SecondChoice, ExtraStones, FirstChoice };
enum class TimeControl : std::uint8_t { Untimed, FiveMinutes, TenPlusFive };
enum class ActionKind : std::uint8_t { Place, TakeBlack, TakeWhite, AddStones, Timeout };

struct Settings {
    Rules rules;
    Mode mode = Mode::Computer;
    Opening opening = Opening::Standard;
    TimeControl time = TimeControl::Untimed;
    int humanSeat = 0;
};

struct Action {
    ActionKind kind = ActionKind::Place;
    Cell cell = -1;
};

struct Event {
    Action action;
    int milliseconds = 0;
};

constexpr int historyCapacity = 512;

class Session {
  public:
    explicit Session(Settings settings = {});

    const Settings& settings() const { return settings_; }
    const Position& position() const { return position_; }
    Phase phase() const { return phase_; }
    int activeSeat() const;
    int seat(Stone stone) const { return stone == Stone::Black ? blackSeat_ : 1 - blackSeat_; }
    bool isComputer(int seat) const;
    bool finished() const { return position_.outcome != Outcome::Playing || timedOut_ >= 0; }
    int winningSeat() const;
    Stone placingStone() const;
    Cell lastMove() const { return lastMove_; }
    bool timed() const { return settings_.time != TimeControl::Untimed; }
    int remaining(int seat) const { return remaining_[seat]; }

    std::string_view placementError(Cell cell) const;
    std::string_view apply(Action action, int milliseconds);
    std::bitset<area> allowedPlacements() const;

    int eventCount() const { return eventCount_; }
    const Event& event(int index) const { return events_[index]; }
    Session replay(int count) const;

  private:
    Settings settings_;
    Position position_;
    Phase phase_ = Phase::Play;
    int blackSeat_ = 0;
    int timedOut_ = -1;
    Cell lastMove_ = -1;
    std::array<int, 2> remaining_{};
    std::array<Event, historyCapacity> events_{};
    int eventCount_ = 0;
};

} // namespace gomoku
