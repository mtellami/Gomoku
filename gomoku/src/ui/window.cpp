#include "ui/window.hpp"

#include "persistence/record.hpp"
#include "ui/board_widget.hpp"
#include "ui/new_game_dialog.hpp"

#include <QFileDialog>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>
#include <limits>
#include <new>

namespace gomoku {
namespace {

QString text(std::string_view view) {
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

QString stoneName(Stone stone) {
    return stone == Stone::Black ? QStringLiteral("Black") : QStringLiteral("White");
}

QString cellName(Cell cell) { return QString("%1%2").arg(QChar('A' + cell % side)).arg(side - cell / side); }

QString seatName(const Session& game, int seat) {
    if (game.settings().mode == Mode::Computer)
        return game.isComputer(seat) ? QStringLiteral("Computer") : QStringLiteral("You");
    if (game.settings().mode == Mode::Spectator)
        return QStringLiteral("Computer %1").arg(seat + 1);
    return QStringLiteral("Player %1").arg(seat + 1);
}

QString timeString(int milliseconds) {
    const int seconds = (milliseconds + 999) / 1000;
    return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
}

Decision fallback(const Session& game) {
    Decision result;
    if (game.placingStone() == Stone::Empty) {
        result.action.kind = ActionKind::TakeWhite;
    } else {
        const auto allowed = game.allowedPlacements();
        for (Cell cell = 0; cell < area; ++cell) {
            if (allowed[cell]) {
                result.action.cell = cell;
                result.search.move = cell;
                break;
            }
        }
    }
    return result;
}

} // namespace

Window::Window(Settings initial, int searchBudget) : game_(initial), searchBudget_(searchBudget) {
    buildUi();

    board_->choose = [this](Cell cell) { place(cell); };
    connect(rematchButton_, &QPushButton::clicked, this, [this] { startGame(Session(game_.settings())); });
    connect(hintButton_, &QPushButton::clicked, this, [this] { startJob(Job::Hint); });
    connect(takeBlack_, &QPushButton::clicked, this, [this] { perform({ActionKind::TakeBlack}); });
    connect(takeWhite_, &QPushButton::clicked, this, [this] { perform({ActionKind::TakeWhite}); });
    connect(addStones_, &QPushButton::clicked, this, [this] { perform({ActionKind::AddStones}); });
    connect(playButton_, &QPushButton::clicked, this, [this] {
        spectatorPlaying_ = !spectatorPlaying_;
        if (!spectatorPlaying_)
            cancelJob();
        refresh();
    });
    connect(stepButton_, &QPushButton::clicked, this, [this] {
        singleStep_ = true;
        startJob(Job::Move);
    });
    connect(previousButton_, &QPushButton::clicked, this,
            [this] { replayAt((replay_ ? replayIndex_ : game_.eventCount()) - 1); });
    connect(nextButton_, &QPushButton::clicked, this, [this] { replayAt(replayIndex_ + 1); });
    connect(liveButton_, &QPushButton::clicked, this, [this] { returnToGame(); });

    pulse_ = new QTimer(this);
    pulse_->setInterval(16);
    connect(pulse_, &QTimer::timeout, this, [this] { tick(); });
    pulse_->start();
    startGame(Session(initial));
}

Window::~Window() {
    pulse_->stop();
    cancelJob();
}

void Window::setFeedback(const QString& message) {
    feedback_->setText(message);
    feedback_->setVisible(!message.isEmpty());
}

void Window::startGame(const Session& game, int storedElapsed) {
    cancelJob();
    game_ = game;
    replay_.reset();
    moves_->setRowCount(0);
    moveEvents_.clear();
    listedEvents_ = 0;
    highlightedMove_ = -1;
    hint_ = -1;
    lastSearch_.reset();
    spectatorPlaying_ = false;
    singleStep_ = false;
    carriedElapsed_ = storedElapsed;
    turnTimer_.start();
    spectacleTimer_.invalidate();
    board_->resetCursor();
    setFeedback({});
    refresh();
    board_->setFocus();
}

void Window::refresh() {
    const Session& visible = replay_ ? *replay_ : game_;
    const auto mode = game_.settings().mode;
    const Position& pos = visible.position();
    const bool human = !replay_ && !game_.finished() && !game_.isComputer(game_.activeSeat());
    const bool chooseColor =
        human && (game_.phase() == Phase::SecondChoice || game_.phase() == Phase::FirstChoice);

    board_->display(visible, replay_ ? -1 : hint_, human);
    refreshMoves();
    refreshPlayers(visible);

    constexpr std::array openingNames{"STANDARD", "PRO", "SWAP", "SWAP2"};
    const bool gameOver = !replay_ && game_.finished();
    const QString tag = replay_ ? "REPLAY"
                        : gameOver
                            ? "GAME OVER"
                            : QString::fromLatin1(openingNames[static_cast<int>(game_.settings().opening)]);
    if (stateTag_->text() != tag) {
        stateTag_->setText(tag);
        stateTag_->setStyleSheet(gameOver ? "color: #fa998b;" : "");
    }

    QString detail;
    if (replay_) {
        state_->setText(QString("Replay · %1 / %2").arg(replayIndex_).arg(game_.eventCount()));
    } else if (gameOver) {
        if (game_.winningSeat() < 0) {
            state_->setText("Draw");
        } else if (pos.outcome == Outcome::Playing) {
            state_->setText(seatName(game_, game_.winningSeat()) + " wins");
            detail = "Time expired";
        } else {
            const Stone winner = pos.outcome == Outcome::BlackWins ? Stone::Black : Stone::White;
            state_->setText(stoneName(winner) + " wins");
            detail = pos.captured[color(winner)] >= 10 ? "Ten stones captured" : "Five in a row";
        }
        if (!detail.isEmpty())
            detail += QString(" · move %1").arg(moveEvents_.size());
    } else if (game_.placingStone() == Stone::Empty) {
        state_->setText(seatName(game_, game_.activeSeat()) + " chooses a color");
    } else if (game_.phase() != Phase::Play) {
        state_->setText(seatName(game_, game_.activeSeat()) + " places " + stoneName(game_.placingStone()));
    } else {
        state_->setText(stoneName(pos.turn) + " to move");
        detail = seatName(game_, game_.activeSeat());
        if (pos.pending != Stone::Empty)
            detail += " · Last chance to capture";
    }
    stateDetail_->setText(detail);
    stateDetail_->setVisible(!detail.isEmpty());

    const auto searchMs =
        job_ != Job::None ? jobTimer_.elapsed() : (lastSearch_ ? lastSearch_->elapsed.count() : 0);
    aiTime_->setText(QString("%1 ms").arg(searchMs));
    if (lastSearch_) {
        QStringList variation;
        for (int i = 0; i < lastSearch_->variationLength; ++i)
            variation << cellName(lastSearch_->variation[i]);
        debug_->setText(QString("Depth %1 · %2 nodes\nScore %3\n%4")
                            .arg(lastSearch_->depth)
                            .arg(lastSearch_->nodes)
                            .arg(lastSearch_->score)
                            .arg(variation.join(' ')));
    } else {
        debug_->setText("Search details appear after an AI move or hint.");
    }

    rematchButton_->setVisible(gameOver);
    hintButton_->setVisible(mode == Mode::Hotseat && !gameOver);
    hintButton_->setEnabled(human && job_ == Job::None && game_.placingStone() != Stone::Empty);
    takeBlack_->setVisible(chooseColor);
    takeWhite_->setVisible(chooseColor);
    addStones_->setVisible(chooseColor && game_.phase() == Phase::SecondChoice &&
                           game_.settings().opening == Opening::Swap2);
    playButton_->parentWidget()->setVisible(mode == Mode::Spectator);
    playButton_->setText(spectatorPlaying_ ? "Pause" : "Play");
    playButton_->setEnabled(!game_.finished() && !replay_);
    stepButton_->setEnabled(!game_.finished() && !replay_ && !spectatorPlaying_ && job_ == Job::None);
    previousButton_->setEnabled(replay_ ? replayIndex_ > 0 : game_.eventCount() > 0);
    nextButton_->setEnabled(replay_ && replayIndex_ < game_.eventCount());
    liveButton_->setEnabled(replay_.has_value());
}

void Window::refreshMoves() {
    while (listedEvents_ < game_.eventCount()) {
        const Event& event = game_.event(listedEvents_++);
        if (event.action.kind != ActionKind::Place)
            continue;
        const int index = static_cast<int>(moveEvents_.size());
        const int row = index / 2;
        if (row == moves_->rowCount())
            moves_->insertRow(row);
        // Placements alternate from Black in all openings, including the extra Swap2 stones.
        const Stone stone = index % 2 == 0 ? Stone::Black : Stone::White;
        auto* move =
            new QTableWidgetItem(BoardWidget::stonePixmap(stone, 13),
                                 QString("%1    %2").arg(index + 1).arg(cellName(event.action.cell)));
        move->setData(
            Qt::AccessibleTextRole,
            QString("Move %1, %2, %3").arg(index + 1).arg(stoneName(stone), cellName(event.action.cell)));
        moves_->setItem(row, index % 2, move);
        moveEvents_.push_back(listedEvents_);
    }

    const int event = replay_ ? replayIndex_ : game_.eventCount();
    const auto shown = std::upper_bound(moveEvents_.begin(), moveEvents_.end(), event) - moveEvents_.begin();
    const int index = static_cast<int>(shown) - 1;
    if (highlightedMove_ != index) {
        if (highlightedMove_ >= 0)
            moves_->item(highlightedMove_ / 2, highlightedMove_ % 2)->setBackground(QBrush());
        if (index >= 0)
            moves_->item(index / 2, index % 2)->setBackground(QColor("#2b3b32"));
        highlightedMove_ = index;
    }
    const QString count = QString("%1 / %2").arg(shown).arg(moveEvents_.size());
    if (moveCount_->text() != count) {
        moveCount_->setText(count);
        if (index >= 0)
            moves_->scrollToItem(moves_->item(index / 2, index % 2));
        else
            moves_->scrollToTop();
    }
    emptyMoves_->setVisible(moveEvents_.empty());
    moves_->setVisible(!moveEvents_.empty());
}

void Window::refreshPlayers(const Session& visible) {
    const bool colorsAssigned = visible.phase() == Phase::Play;
    const int spent = replay_ || visible.finished() || !visible.timed() ? 0 : elapsed();
    for (int i = 0; i < 2; ++i) {
        const Stone stone = i == 0 ? Stone::Black : Stone::White;
        const int seat = colorsAssigned ? visible.seat(stone) : i;
        playerStone_[i]->setVisible(colorsAssigned);
        playerName_[i]->setText(seatName(visible, seat));
        QStringList detail;
        if (visible.position().rules.captures && colorsAssigned)
            detail << QString("%1 captured").arg(visible.position().captured[i]);
        if (visible.timed())
            detail << timeString(
                std::max(0, visible.remaining(seat) - (visible.activeSeat() == seat ? spent : 0)));
        playerDetail_[i]->setText(detail.join(" · "));
        playerDetail_[i]->setVisible(!detail.empty());
    }
}

int Window::elapsed() const {
    const qint64 milliseconds = carriedElapsed_ + (turnTimer_.isValid() ? turnTimer_.elapsed() : 0);
    return static_cast<int>(std::min<qint64>(milliseconds, std::numeric_limits<int>::max()));
}

bool Window::checkTimeout() {
    if (!game_.timed() || game_.finished() || elapsed() < game_.remaining(game_.activeSeat()))
        return false;
    cancelJob();
    game_.apply({ActionKind::Timeout}, elapsed());
    hint_ = -1;
    setFeedback({});
    refresh();
    return true;
}

void Window::place(Cell cell) {
    if (replay_ || game_.isComputer(game_.activeSeat()))
        return;
    perform({ActionKind::Place, cell});
}

void Window::perform(Action action) {
    if (replay_ || checkTimeout())
        return;
    if (action.kind == ActionKind::Place) {
        if (const auto error = game_.placementError(action.cell); !error.empty()) {
            setFeedback(text(error));
            return;
        }
    }
    const auto error = game_.apply(action, elapsed());
    if (!error.empty()) {
        if (!checkTimeout())
            setFeedback(text(error));
        return;
    }
    cancelJob();
    hint_ = -1;
    carriedElapsed_ = 0;
    turnTimer_.restart();
    spectacleTimer_.start();
    setFeedback({});
    refresh();
}

void Window::startJob(Job kind) {
    if (job_ != Job::None || replay_ || game_.finished())
        return;
    job_ = kind;
    jobTimer_.start();
    setFeedback({});
    const int budget =
        game_.timed()
            ? std::min(searchBudget_, std::max(0, game_.remaining(game_.activeSeat()) - elapsed() - 20))
            : searchBudget_;
    try {
        worker_ = std::jthread([this, snapshot = game_, budget](const std::stop_token& stop) {
            Decision decision;
            try {
                decision = computerDecision(snapshot, budget, stop);
            } catch (...) {
                decision = fallback(snapshot);
            }
            if (!stop.stop_requested()) {
                const std::lock_guard lock(resultMutex_);
                workerResult_ = decision;
            }
        });
    } catch (...) {
        job_ = Job::None;
        accept(fallback(game_), kind);
    }
    refresh();
}

void Window::cancelJob() {
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    const std::lock_guard lock(resultMutex_);
    workerResult_.reset();
    job_ = Job::None;
}

void Window::accept(Decision decision, Job kind) {
    if (replay_ || checkTimeout())
        return;
    decision.search.elapsed = std::chrono::milliseconds(jobTimer_.elapsed());
    lastSearch_ = decision.search;
    if (kind == Job::Hint) {
        if (decision.action.kind == ActionKind::Place && game_.placementError(decision.action.cell).empty()) {
            hint_ = decision.action.cell;
            setFeedback("Suggested move " + cellName(hint_));
        }
    } else {
        singleStep_ = false;
        perform(decision.action);
    }
    refresh();
}

void Window::tick() {
    if (checkTimeout())
        return;
    std::optional<Decision> result;
    {
        const std::lock_guard lock(resultMutex_);
        result.swap(workerResult_);
    }
    if (result) {
        const auto kind = job_;
        cancelJob();
        accept(*result, kind);
    }
    if (!replay_ && !game_.finished() && job_ == Job::None && game_.isComputer(game_.activeSeat())) {
        if (game_.settings().mode != Mode::Spectator || singleStep_ ||
            (spectatorPlaying_ && (!spectacleTimer_.isValid() || spectacleTimer_.elapsed() >= 170)))
            startJob(Job::Move);
    }
    if (game_.timed() || job_ != Job::None)
        refresh();
}

void Window::replayAt(int index) {
    if (index < 0 || index > game_.eventCount())
        return;
    cancelJob();
    spectatorPlaying_ = false;
    singleStep_ = false;
    replayIndex_ = index;
    replay_ = game_.replay(index);
    setFeedback({});
    refresh();
}

void Window::returnToGame() {
    replay_.reset();
    refresh();
    board_->setFocus();
}

void Window::save() {
    const auto path =
        QFileDialog::getSaveFileName(this, "Save game", {}, "Gomoku game (*.gomoku);;All files (*)");
    if (path.isEmpty())
        return;
    const int savedElapsed = elapsed();
    checkTimeout();
    QString error;
    try {
        if (saveRecord(path, game_, savedElapsed, error))
            setFeedback("Game saved.");
        else
            setFeedback(error);
    } catch (const std::bad_alloc&) {
        setFeedback("There is not enough memory to save the game.");
    }
}

void Window::load() {
    const auto path =
        QFileDialog::getOpenFileName(this, "Open game", {}, "Gomoku game (*.gomoku);;All files (*)");
    if (path.isEmpty())
        return;
    QString error;
    try {
        if (auto game = loadRecord(path, error))
            startGame(game->session, game->elapsed);
        else
            setFeedback(error);
    } catch (const std::bad_alloc&) {
        setFeedback("There is not enough memory to open the game.");
    }
}

void Window::chooseGame() {
    if (const auto settings = chooseGameSettings(this, game_.settings()))
        startGame(Session(*settings));
}

} // namespace gomoku
