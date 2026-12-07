#include "record.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cmath>
#include <limits>

namespace gomoku {
namespace {

constexpr int version = 1;
constexpr int maxRecordBytes = 128 * 1024;

bool integer(const QJsonValue& value, int low, int high, int& result) {
    if (!value.isDouble())
        return false;
    const double number = value.toDouble();
    if (number < low || number > high || std::trunc(number) != number)
        return false;
    result = static_cast<int>(number);
    return true;
}

} // namespace

QByteArray encodeRecord(const Session& session, int elapsed) {
    const Settings& settings = session.settings();
    QJsonArray history;
    for (int i = 0; i < session.eventCount(); ++i) {
        const Event& event = session.event(i);
        history.append(QJsonArray{static_cast<int>(event.action.kind), event.action.cell, event.milliseconds});
    }
    const QJsonObject record{
        {"version", version},
        {"mode", static_cast<int>(settings.mode)},
        {"opening", static_cast<int>(settings.opening)},
        {"clock", static_cast<int>(settings.time)},
        {"humanSeat", settings.humanSeat},
        {"captures", settings.rules.captures},
        {"endgameCapture", settings.rules.endgameCapture},
        {"doubleThree", settings.rules.doubleThree},
        {"elapsed", session.timed() && !session.finished() ? elapsed : 0},
        {"events", history},
    };
    return QJsonDocument(record).toJson(QJsonDocument::Compact);
}

std::optional<SavedGame> decodeRecord(const QByteArray& bytes, QString& error) {
    error = QStringLiteral("Invalid Gomoku game record.");
    if (bytes.size() > maxRecordBytes)
        return {};
    const auto document = QJsonDocument::fromJson(bytes);
    if (!document.isObject())
        return {};
    const auto record = document.object();
    int recordVersion = 0;
    int mode = 0;
    int opening = 0;
    int clock = 0;
    int humanSeat = 0;
    int elapsed = 0;
    if (!integer(record.value("version"), version, version, recordVersion) ||
        !integer(record.value("mode"), 0, static_cast<int>(Mode::Spectator), mode) ||
        !integer(record.value("opening"), 0, static_cast<int>(Opening::Swap2), opening) ||
        !integer(record.value("clock"), 0, static_cast<int>(TimeControl::TenPlusFive), clock) ||
        !integer(record.value("humanSeat"), 0, 1, humanSeat) ||
        !integer(record.value("elapsed"), 0, std::numeric_limits<int>::max(), elapsed) ||
        !record.value("captures").isBool() || !record.value("endgameCapture").isBool() ||
        !record.value("doubleThree").isBool() || !record.value("events").isArray())
        return {};

    Settings settings;
    settings.mode = static_cast<Mode>(mode);
    settings.opening = static_cast<Opening>(opening);
    settings.time = static_cast<TimeControl>(clock);
    settings.humanSeat = humanSeat;
    settings.rules = {record.value("captures").toBool(), record.value("endgameCapture").toBool(),
                      record.value("doubleThree").toBool()};
    if ((!settings.rules.captures && settings.rules.endgameCapture) ||
        (settings.mode == Mode::Spectator && settings.time != TimeControl::Untimed))
        return {};

    Session session(settings);
    const auto events = record.value("events").toArray();
    if (events.size() > historyCapacity)
        return {};
    for (const auto& item : events) {
        const auto event = item.toArray();
        int kind, cell, ms;
        if (event.size() != 3 ||
            !integer(event[0], 0, static_cast<int>(ActionKind::Timeout), kind) ||
            !integer(event[1], -1, area - 1, cell) ||
            !integer(event[2], 0, std::numeric_limits<int>::max(), ms))
            return {};
        const auto action = static_cast<ActionKind>(kind);
        if ((action == ActionKind::Place ? !validCell(cell) : cell != -1) ||
            (!session.timed() && ms != 0) || !session.apply({action, cell}, ms).empty())
            return {};
    }
    if (session.timed() && !session.finished()) {
        if (elapsed >= session.remaining(session.activeSeat()))
            return {};
    } else if (elapsed != 0) {
        return {};
    }
    error.clear();
    return SavedGame{session, elapsed};
}

bool saveRecord(const QString& path, const Session& session, int elapsed, QString& error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return false;
    }
    const auto data = encodeRecord(session, elapsed);
    if (file.write(data) != data.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

std::optional<SavedGame> loadRecord(const QString& path, QString& error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return {};
    }
    return decodeRecord(file.read(maxRecordBytes + 1), error);
}

} // namespace gomoku
