#pragma once

#include "core/position.hpp"

#include <array>
#include <chrono>
#include <memory_resource>
#include <stop_token>

namespace gomoku {

constexpr int maxDepth = 10;

struct SearchOptions {
    std::chrono::milliseconds budget{450};
    int depth = maxDepth;
    int proPlacements = -1;
    std::pmr::memory_resource* memory = std::pmr::get_default_resource();
};

struct SearchResult {
    Cell move = -1;
    int depth = 0;
    int score = 0;
    std::uint64_t nodes = 0;
    std::chrono::milliseconds elapsed{};
    std::array<Cell, maxDepth> variation{};
    int variationLength = 0;
    bool tableAvailable = false;
};

int evaluate(const Position& position, Stone perspective);
SearchResult findMove(Position position, const SearchOptions& options = {}, const std::stop_token& stop = {});

} // namespace gomoku
