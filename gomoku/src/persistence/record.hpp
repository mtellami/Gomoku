#pragma once

#include "core/session.hpp"

#include <QByteArray>
#include <QString>
#include <optional>

namespace gomoku {

struct SavedGame {
    Session session;
    int elapsed = 0;
};

QByteArray encodeRecord(const Session& session, int elapsed);
std::optional<SavedGame> decodeRecord(const QByteArray& record, QString& error);
bool saveRecord(const QString& path, const Session& session, int elapsed, QString& error);
std::optional<SavedGame> loadRecord(const QString& path, QString& error);

} // namespace gomoku
