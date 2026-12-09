#pragma once

#include "core/session.hpp"

#include <optional>

class QWidget;

namespace gomoku {

std::optional<Settings> chooseGameSettings(QWidget* parent, const Settings& current);

} // namespace gomoku
