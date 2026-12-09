#include "persistence/record.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cmath>
#include <limits>

namespace gomoku {
namespace {

constexpr int maxRecordBytes = 128 * 1024;
constexpr Settings defaults;

bool integer(const QJsonValue& value, int low, int high, int& result) {
    if (!value.isDouble())
        return false;
    const double number = value.toDouble();
    if (number < low || number > high || std::trunc(number) != number)
        return false;
    result = static_cast<int>(number);
    return true;
}

bool optionalInteger(const QJsonValue& value, int low, int high, int& result) {
    return value.isUndefined() || integer(value, low, high, result);
}

bool optionalBool(const QJsonValue& value, bool& result) {
    if (value.isUndefined())
        return true;
    if (!value.isBool())
        return false;
    result = value.toBool();
    return true;
}

} // namespace

QByteArray encodeRecord(const Session& session, int elapsed) {
    const Settings& settings = session.settings();
    QJsonArray history;
    for (int i = 0; i < session.eventCount(); ++i) {
        const Event& event = session.event(i);
        history.append(
            QJsonArray{static_cast<int>(event.action.kind), event.action.cell, event.milliseconds});
    }
    QJsonObject record{{"events", history}};
    if (settings.mode != defaults.mode)
        record.insert("mode", static_cast<int>(settings.mode));
    if (settings.opening != defaults.opening)
        record.insert("opening", static_cast<int>(settings.opening));
    if (session.timed())
        record.insert("clock", static_cast<int>(settings.time));
    if (settings.mode == Mode::Computer && settings.humanSeat != defaults.humanSeat)
        record.insert("humanSeat", settings.humanSeat);
    if (settings.rules.captures != defaults.rules.captures)
        record.insert("captures", settings.rules.captures);
    if (settings.rules.captures && settings.rules.endgameCapture != defaults.rules.endgameCapture)
        record.insert("endgameCapture", settings.rules.endgameCapture);
    if (settings.rules.doubleThree != defaults.rules.doubleThree)
        record.insert("doubleThree", settings.rules.doubleThree);
    if (session.timed() && !session.finished() && elapsed != 0)
        record.insert("elapsed", elapsed);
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
    int mode = static_cast<int>(defaults.mode);
    int opening = static_cast<int>(defaults.opening);
    int clock = static_cast<int>(defaults.time);
    Settings settings = defaults;
    int elapsed = 0;
    const auto eventsValue = record.value("events");
    if (!eventsValue.isArray() ||
        !optionalInteger(record.value("mode"), 0, static_cast<int>(Mode::Spectator), mode) ||
        !optionalInteger(record.value("opening"), 0, static_cast<int>(Opening::Swap2), opening) ||
        !optionalInteger(record.value("clock"), 0, static_cast<int>(TimeControl::TenPlusFive), clock) ||
        !optionalInteger(record.value("humanSeat"), 0, 1, settings.humanSeat) ||
        !optionalInteger(record.value("elapsed"), 0, std::numeric_limits<int>::max(), elapsed) ||
        !optionalBool(record.value("captures"), settings.rules.captures) ||
        !optionalBool(record.value("doubleThree"), settings.rules.doubleThree))
        return {};

    settings.rules.endgameCapture = settings.rules.captures && defaults.rules.endgameCapture;
    if (!optionalBool(record.value("endgameCapture"), settings.rules.endgameCapture))
        return {};

    settings.mode = static_cast<Mode>(mode);
    settings.opening = static_cast<Opening>(opening);
    settings.time = static_cast<TimeControl>(clock);
    if ((!settings.rules.captures && settings.rules.endgameCapture) ||
        (settings.mode == Mode::Spectator && settings.time != TimeControl::Untimed))
        return {};

    Session session(settings);
    const auto events = eventsValue.toArray();
    if (events.size() > historyCapacity)
        return {};
    for (const auto& item : events) {
        const auto event = item.toArray();
        int kind, cell, ms;
        if (event.size() != 3 || !integer(event[0], 0, static_cast<int>(ActionKind::Timeout), kind) ||
            !integer(event[1], -1, area - 1, cell) ||
            !integer(event[2], 0, std::numeric_limits<int>::max(), ms))
            return {};
        const auto action = static_cast<ActionKind>(kind);
        if ((action == ActionKind::Place ? !validCell(cell) : cell != -1) || (!session.timed() && ms != 0) ||
            !session.apply({action, cell}, ms).empty())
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
