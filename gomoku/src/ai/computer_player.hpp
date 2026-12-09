#pragma once

#include "ai/search.hpp"
#include "core/session.hpp"

#include <stop_token>

namespace gomoku {

struct Decision {
    Action action;
    SearchResult search;
};

Decision computerDecision(const Session& session, int budgetMs, const std::stop_token& stop = {});

} // namespace gomoku
