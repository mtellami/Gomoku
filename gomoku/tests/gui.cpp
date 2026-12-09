#include "persistence/record.hpp"
#include "ui/window.hpp"

#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest/QTest>
#include <cstdlib>
#include <functional>
#include <iostream>

using namespace gomoku;

namespace {

#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition)) {                                                                                  \
            std::cerr << __FILE__ << ':' << __LINE__ << ": " << #condition << '\n';                          \
            std::exit(1);                                                                                    \
        }                                                                                                    \
    } while (false)

template <class Widget> Widget* child(Window& window, const char* name) {
    auto* widget = window.findChild<Widget*>(QString::fromLatin1(name));
    CHECK(widget);
    return widget;
}

QPushButton* button(Window& window, const char* name) { return child<QPushButton>(window, name); }

QString label(Window& window, const char* name) { return child<QLabel>(window, name)->text(); }

void waitFor(const std::function<bool()>& predicate, int maximum = 1200) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < maximum)
        QTest::qWait(10);
    CHECK(predicate());
}

void records() {
    Settings settings;
    settings.mode = Mode::Hotseat;
    settings.opening = Opening::Swap2;
    settings.time = TimeControl::TenPlusFive;
    settings.rules.doubleThree = false;
    Session game(settings);
    CHECK(game.apply({ActionKind::Place, center}, 800).empty());
    CHECK(game.apply({ActionKind::Place, center + 1}, 400).empty());
    CHECK(game.apply({ActionKind::Place, center + side}, 200).empty());
    CHECK(game.apply({ActionKind::TakeWhite}, 200).empty());
    CHECK(game.apply({ActionKind::Place, center - side}, 100).empty());
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const auto path = dir.filePath("test.gomoku");
    QString error;
    CHECK(saveRecord(path, game, 181, error));
    const auto loaded = loadRecord(path, error);
    CHECK(loaded.has_value());
    CHECK(loaded->elapsed == 181);
    CHECK(loaded->session.position().key() == game.position().key());
    CHECK(loaded->session.settings().rules == game.settings().rules);
    CHECK(loaded->session.remaining(1) == game.remaining(1));
    CHECK(loaded->session.seat(Stone::White) == 1);
    CHECK(loaded->session.replay(3).phase() == Phase::SecondChoice);
    CHECK(loaded->session.eventCount() == 5);
    CHECK(encodeRecord(Session{}, 0) == R"({"events":[]})");
    const auto legacy = decodeRecord(
        R"({"version":1,"mode":2,"opening":0,"clock":0,"humanSeat":0,)"
        R"("captures":true,"endgameCapture":true,"doubleThree":true,"elapsed":0,"events":[[0,180,0]]})",
        error);
    CHECK(legacy && legacy->session.settings().mode == Mode::Spectator);
    CHECK(legacy->session.lastMove() == center);
    CHECK(encodeRecord(legacy->session, legacy->elapsed) == R"({"events":[[0,180,0]],"mode":2})");

    Settings custom;
    custom.humanSeat = 1;
    custom.rules.captures = false;
    const auto compact = encodeRecord(Session(custom), 0);
    CHECK(compact == R"({"captures":false,"events":[],"humanSeat":1})");
    const auto restored = decodeRecord(compact, error);
    CHECK(restored && restored->session.settings().humanSeat == 1);
    CHECK((restored->session.settings().rules == Rules{false, false, true}));
    CHECK(!decodeRecord(R"({"events":[],"clock":null})", error));
    CHECK(!decodeRecord("invalid", error));
    auto corrupt = encodeRecord(game, 181);
    corrupt.replace("[0,181,400]", "[0,180,400]");
    CHECK(!decodeRecord(corrupt, error));
    CHECK(!decodeRecord(encodeRecord(game, game.remaining(game.activeSeat())), error));

    Session capture;
    CHECK(capture.apply({ActionKind::Place, 177}, 0).empty());
    CHECK(capture.apply({ActionKind::Place, 178}, 0).empty());
    CHECK(capture.apply({ActionKind::Place, 0}, 0).empty());
    CHECK(capture.apply({ActionKind::Place, 179}, 0).empty());
    CHECK(capture.apply({ActionKind::Place, 180}, 0).empty());
    const auto captureRecord = decodeRecord(encodeRecord(capture, 0), error);
    CHECK(captureRecord.has_value());
    CHECK(captureRecord->session.position().captured[0] == 2);
    CHECK(captureRecord->session.replay(4).position().board.at(178) == Stone::White);
    CHECK(captureRecord->session.replay(5).position().board.at(178) == Stone::Empty);
}

void hotseat() {
    Settings settings;
    settings.mode = Mode::Hotseat;
    Window window(settings, 60);
    window.show();
    auto* board = child<QWidget>(window, "board");
    CHECK(label(window, "state").contains("Black"));
    QTest::keyClick(board, Qt::Key_Return);
    CHECK(label(window, "state").contains("White"));
    QTest::keyClick(board, Qt::Key_Space);
    CHECK(label(window, "feedback").contains("occupied"));
    CHECK(label(window, "state").contains("White"));
    QTest::mouseClick(button(window, "hint"), Qt::LeftButton);
    waitFor([&] { return label(window, "feedback").startsWith("Suggested move "); });
    CHECK(label(window, "aiTime").contains("ms"));
    CHECK(label(window, "debug").contains("Depth"));

    QTest::mouseClick(button(window, "replayBack"), Qt::LeftButton);
    CHECK(label(window, "state").contains("Replay"));
    CHECK(!button(window, "hint")->isEnabled());
    QTest::mouseClick(button(window, "replayLive"), Qt::LeftButton);
    CHECK(label(window, "state").contains("White"));
}

void computerAndRestart() {
    Window window({}, 200);
    window.show();
    auto* board = child<QWidget>(window, "board");
    QTest::keyClick(board, Qt::Key_Return);
    CHECK(label(window, "state").contains("White"));
    waitFor([&] { return label(window, "aiTime") != "0 ms"; });

    QTimer::singleShot(0, [] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dialog);
        auto* start = dialog->findChild<QPushButton*>("startGame");
        CHECK(start);
        QTest::mouseClick(start, Qt::LeftButton);
    });
    QTest::mouseClick(button(window, "newGame"), Qt::LeftButton);
    CHECK(label(window, "state").contains("Black"));
    QTest::qWait(250);
    CHECK(label(window, "state").contains("Black"));

    QTest::keyClick(board, Qt::Key_Return);
    waitFor([&] { return label(window, "state").contains("Black"); });
    CHECK(label(window, "debug").contains("nodes"));
}

void spectator() {
    Settings settings;
    settings.mode = Mode::Spectator;
    Window window(settings, 35);
    window.show();
    CHECK(label(window, "state").contains("Black"));
    QTest::mouseClick(button(window, "spectatorStep"), Qt::LeftButton);
    waitFor([&] { return label(window, "state").contains("White"); });
    QTest::qWait(200);
    CHECK(label(window, "state").contains("White"));
    QTest::mouseClick(button(window, "spectatorPlay"), Qt::LeftButton);
    waitFor([&] { return label(window, "state").contains("Black"); });
    QTest::mouseClick(button(window, "spectatorPlay"), Qt::LeftButton);
    CHECK(button(window, "spectatorPlay")->text() == "Play");
    QTest::qWait(200);
    CHECK(label(window, "state").contains("Black"));
}

} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    records();
    hotseat();
    computerAndRestart();
    spectator();
    std::cout << "Qt gameplay, hint, timer, restart, spectator and record tests passed.\n";
}
