#include "window.hpp"

#include "record.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRadialGradient>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace gomoku {
namespace {

QString text(std::string_view view) {
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

QString stoneName(Stone stone) {
    return stone == Stone::Black ? QStringLiteral("Black") : QStringLiteral("White");
}

QString cellName(Cell cell) {
    return QString("%1%2").arg(QChar('A' + cell % side)).arg(side - cell / side);
}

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

QPushButton* button(const QString& label, const char* name, QWidget* parent) {
    auto* control = new QPushButton(label, parent);
    control->setObjectName(QString::fromLatin1(name));
    return control;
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

class BoardWidget : public QWidget {
public:
    explicit BoardWidget(QWidget* parent) : QWidget(parent) {
        setObjectName("board");
        setAccessibleName("Gomoku board");
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        setMinimumSize(380, 380);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void display(const Session& game, Cell hint, bool enabled) {
        const auto key = game.position().board.key();
        const auto placing = game.placingStone();
        if (game_ != &game || key_ != key || lastMove_ != game.lastMove() ||
            placing_ != placing || hint_ != hint || enabled_ != enabled) {
            game_ = &game;
            key_ = key;
            lastMove_ = game.lastMove();
            placing_ = placing;
            hint_ = hint;
            enabled_ = enabled;
            update();
        }
    }

    void resetCursor() {
        cursor_ = center;
        hover_ = -1;
        update();
    }

    std::function<void(Cell)> choose;

protected:
    void paintEvent(QPaintEvent*) override {
        if (!game_)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF wood = panel();
        QLinearGradient gradient(wood.topLeft(), wood.bottomRight());
        gradient.setColorAt(0, QColor("#f1d7a1"));
        gradient.setColorAt(1, QColor("#dca86c"));
        painter.setPen(QPen(QColor("#b98955"), 1));
        painter.setBrush(gradient);
        painter.drawRoundedRect(wood, 12, 12);

        const QRectF grid = intersections();
        const qreal spacing = grid.width() / (side - 1);
        painter.setPen(QPen(QColor("#725239"), 1));
        QFont font = painter.font();
        font.setPixelSize(std::max(9, static_cast<int>(spacing * .43)));
        painter.setFont(font);
        for (int i = 0; i < side; ++i) {
            const qreal x = grid.left() + i * spacing;
            const qreal y = grid.top() + i * spacing;
            painter.drawLine(QPointF(x, grid.top()), QPointF(x, grid.bottom()));
            painter.drawLine(QPointF(grid.left(), y), QPointF(grid.right(), y));
            painter.drawText(QRectF(x - spacing / 2, grid.bottom() + spacing * .6, spacing, spacing),
                             Qt::AlignCenter, QString(QChar('A' + i)));
            painter.drawText(QRectF(grid.left() - spacing * 1.65, y - spacing / 2, spacing, spacing),
                             Qt::AlignCenter, QString::number(side - i));
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#725239"));
        for (int row : {3, 9, 15})
            for (int col : {3, 9, 15})
                painter.drawEllipse(point(row * side + col), spacing * .09, spacing * .09);

        const Board& board = game_->position().board;
        for (Cell cell = 0; cell < area; ++cell) {
            if (board.at(cell) != Stone::Empty)
                drawStone(painter, point(cell), spacing * .43, board.at(cell));
        }
        if (game_->lastMove() >= 0) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor("#d67b40"), 2.2));
            painter.drawEllipse(point(game_->lastMove()), spacing * .2, spacing * .2);
        }
        if (hint_ >= 0) {
            painter.setPen(QPen(QColor("#0d6964"), 2.5, Qt::DashLine));
            painter.setBrush(QColor(19, 120, 111, 55));
            painter.drawEllipse(point(hint_), spacing * .4, spacing * .4);
        }
        if (enabled_ && game_->placingStone() != Stone::Empty) {
            if (hover_ >= 0 && board.at(hover_) == Stone::Empty) {
                painter.save();
                painter.setOpacity(.42);
                drawStone(painter, point(hover_), spacing * .41, game_->placingStone());
                painter.restore();
            }
            if (hasFocus() && (hover_ < 0 || keyboard_)) {
                QPen focus(QColor("#0d6964"), 2);
                painter.setPen(focus);
                painter.setBrush(Qt::NoBrush);
                const QPointF at = point(cursor_);
                painter.drawRoundedRect(QRectF(at.x() - spacing / 2, at.y() - spacing / 2,
                                               spacing, spacing), 4, 4);
            }
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        keyboard_ = false;
        hover_ = hit(event->position());
        update();
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (!enabled_ || event->button() != Qt::LeftButton)
            return;
        const Cell cell = hit(event->position());
        if (cell >= 0) {
            cursor_ = cell;
            if (choose)
                choose(cell);
        }
    }

    void leaveEvent(QEvent*) override {
        hover_ = -1;
        update();
    }

    void focusInEvent(QFocusEvent* event) override {
        QWidget::focusInEvent(event);
        update();
    }

    void focusOutEvent(QFocusEvent* event) override {
        QWidget::focusOutEvent(event);
        update();
    }

    void keyPressEvent(QKeyEvent* event) override {
        if (!enabled_) {
            QWidget::keyPressEvent(event);
            return;
        }
        keyboard_ = true;
        int row = cursor_ / side;
        int col = cursor_ % side;
        switch (event->key()) {
        case Qt::Key_Left: --col; break;
        case Qt::Key_Right: ++col; break;
        case Qt::Key_Up: --row; break;
        case Qt::Key_Down: ++row; break;
        case Qt::Key_Space:
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (choose)
                choose(cursor_);
            return;
        default:
            QWidget::keyPressEvent(event);
            return;
        }
        cursor_ = std::clamp(row, 0, side - 1) * side + std::clamp(col, 0, side - 1);
        update();
    }

private:
    const Session* game_ = nullptr;
    std::uint64_t key_ = 0;
    Cell lastMove_ = -1;
    Stone placing_ = Stone::Empty;
    Cell cursor_ = center;
    Cell hover_ = -1;
    Cell hint_ = -1;
    bool enabled_ = true;
    bool keyboard_ = false;

    QRectF panel() const {
        const qreal dimension = std::min(width(), height()) - 4;
        return QRectF((width() - dimension) / 2, (height() - dimension) / 2, dimension, dimension);
    }

    QRectF intersections() const {
        const QRectF rect = panel();
        const qreal inset = rect.width() * .081;
        return rect.adjusted(inset, inset, -inset, -inset);
    }

    QPointF point(Cell cell) const {
        const QRectF rect = intersections();
        const qreal spacing = rect.width() / (side - 1);
        return {rect.left() + (cell % side) * spacing, rect.top() + (cell / side) * spacing};
    }

    Cell hit(QPointF cursor) const {
        const QRectF rect = intersections();
        const qreal spacing = rect.width() / (side - 1);
        const qreal x = (cursor.x() - rect.left()) / spacing;
        const qreal y = (cursor.y() - rect.top()) / spacing;
        const int row = qRound(y);
        const int col = qRound(x);
        return onBoard(row, col) && std::abs(x - col) <= .47 && std::abs(y - row) <= .47
            ? row * side + col : -1;
    }

    static void drawStone(QPainter& painter, QPointF at, qreal radius, Stone color) {
        const bool black = color == Stone::Black;
        QRadialGradient fill(at - QPointF(radius * .3, radius * .35), radius * 1.45);
        fill.setColorAt(0, QColor(black ? "#53565a" : "#fffdf5"));
        fill.setColorAt(1, QColor(black ? "#17191b" : "#d2cabb"));
        painter.setPen(QPen(QColor(black ? "#131518" : "#9f9384"), .8));
        painter.setBrush(fill);
        painter.drawEllipse(at, radius, radius);
    }
};

Window::Window(Settings initial, int searchBudget)
    : game_(initial), searchBudget_(searchBudget) {
    setWindowTitle("Gomoku");
    resize(1050, 790);
    setMinimumSize(700, 540);
    setStyleSheet(R"(
        Window, QWidget#surface { background: #f8f5ec; color: #232e29; }
        QLabel { color: #232e29; }
        QLabel#title { font-size: 30px; font-weight: 700; }
        QLabel#state { font-size: 18px; font-weight: 700; }
        QLabel#feedback { color: #8a421e; }
        QLabel#aiTime { color: #0e6058; font-weight: 650; }
        QGroupBox { background: #fffdf7; border: 1px solid #e1dac9; border-radius: 10px;
                    margin-top: 12px; padding: 12px 0 0; font-weight: 650; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; }
        QPushButton { border: 1px solid #cfc8b6; border-radius: 6px; background: #fffdf7;
                      color: #232e29; min-height: 26px; padding: 4px 9px; }
        QPushButton:hover { background: #eee9db; }
        QPushButton:focus { border: 2px solid #167a70; }
        QPushButton:disabled { color: #777e76; background: #f5f2e9; }
        QPushButton#newGame { background: #175c50; color: #ffffff; border-color: #175c50; }
        QPushButton#newGame:hover { background: #226e61; }
    )");
    setObjectName("surface");

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 14, 20, 16);
    layout->setSpacing(12);

    auto* top = new QHBoxLayout;
    auto* title = new QLabel("Gomoku", this);
    title->setObjectName("title");
    auto* newGame = button("New game", "newGame", this);
    auto* loadButton = button("Open game…", "load", this);
    saveButton_ = button("Save game…", "save", this);
    top->addWidget(title);
    top->addStretch();
    top->addWidget(loadButton);
    top->addWidget(saveButton_);
    top->addWidget(newGame);
    layout->addLayout(top);

    auto* body = new QHBoxLayout;
    body->setSpacing(18);
    board_ = new BoardWidget(this);
    body->addWidget(board_, 1);

    auto* sidebar = new QWidget(this);
    sidebar->setMinimumWidth(228);
    sidebar->setMaximumWidth(282);
    auto* status = new QVBoxLayout(sidebar);
    status->setContentsMargins(0, 0, 0, 0);
    status->setSpacing(10);
    body->addWidget(sidebar);
    layout->addLayout(body, 1);

    auto* gamePanel = new QGroupBox("Game", sidebar);
    auto* stats = new QVBoxLayout(gamePanel);
    state_ = new QLabel(gamePanel);
    state_->setObjectName("state");
    state_->setWordWrap(true);
    captures_ = new QLabel(gamePanel);
    captures_->setObjectName("captures");
    clock_ = new QLabel(gamePanel);
    clock_->setObjectName("clock");
    aiTime_ = new QLabel(gamePanel);
    aiTime_->setObjectName("aiTime");
    feedback_ = new QLabel(gamePanel);
    feedback_->setObjectName("feedback");
    feedback_->setWordWrap(true);
    for (auto* item : {state_, captures_, clock_, aiTime_, feedback_})
        stats->addWidget(item);
    hintButton_ = button("Suggest move", "hint", gamePanel);
    stats->addWidget(hintButton_);

    auto* choices = new QHBoxLayout;
    takeBlack_ = button("Take Black", "takeBlack", gamePanel);
    takeWhite_ = button("Take White", "takeWhite", gamePanel);
    choices->addWidget(takeBlack_);
    choices->addWidget(takeWhite_);
    stats->addLayout(choices);
    addStones_ = button("Add two stones", "addStones", gamePanel);
    stats->addWidget(addStones_);
    status->addWidget(gamePanel);

    auto* spectator = new QGroupBox("Spectator", sidebar);
    auto* viewing = new QHBoxLayout(spectator);
    playButton_ = button("Play", "spectatorPlay", spectator);
    stepButton_ = button("Step", "spectatorStep", spectator);
    viewing->addWidget(playButton_);
    viewing->addWidget(stepButton_);
    status->addWidget(spectator);

    auto* replayControls = new QGroupBox("Replay", sidebar);
    auto* replayLayout = new QHBoxLayout(replayControls);
    previousButton_ = button("Back", "replayBack", replayControls);
    nextButton_ = button("Next", "replayNext", replayControls);
    liveButton_ = button("Live", "replayLive", replayControls);
    replayLayout->addWidget(previousButton_);
    replayLayout->addWidget(nextButton_);
    replayLayout->addWidget(liveButton_);
    status->addWidget(replayControls);

    auto* debugButton = button("Search details", "debugToggle", sidebar);
    debugButton->setCheckable(true);
    debug_ = new QLabel(sidebar);
    debug_->setObjectName("debug");
    debug_->setWordWrap(true);
    debug_->setVisible(false);
    status->addWidget(debugButton);
    status->addWidget(debug_);
    status->addStretch();

    board_->choose = [this](Cell cell) { place(cell); };
    connect(newGame, &QPushButton::clicked, this, [this] { chooseGame(); });
    connect(loadButton, &QPushButton::clicked, this, [this] { load(); });
    connect(saveButton_, &QPushButton::clicked, this, [this] { save(); });
    connect(hintButton_, &QPushButton::clicked, this, [this] { startJob(Job::Hint); });
    connect(takeBlack_, &QPushButton::clicked, this, [this] { perform({ActionKind::TakeBlack}); });
    connect(takeWhite_, &QPushButton::clicked, this, [this] { perform({ActionKind::TakeWhite}); });
    connect(addStones_, &QPushButton::clicked, this, [this] { perform({ActionKind::AddStones}); });
    connect(debugButton, &QPushButton::toggled, debug_, &QLabel::setVisible);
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
    connect(previousButton_, &QPushButton::clicked, this, [this] {
        replayAt((replay_ ? replayIndex_ : game_.eventCount()) - 1);
    });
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

void Window::startGame(Session game, int storedElapsed) {
    cancelJob();
    game_ = std::move(game);
    replay_.reset();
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
    const bool chooseColor = human &&
        (game_.phase() == Phase::SecondChoice || game_.phase() == Phase::FirstChoice);

    board_->display(visible, replay_ ? -1 : hint_, human);
    if (replay_)
        state_->setText(QString("Replay · %1 / %2").arg(replayIndex_).arg(game_.eventCount()));
    else if (game_.finished()) {
        if (game_.winningSeat() < 0)
            state_->setText("Draw");
        else if (pos.outcome == Outcome::Playing)
            state_->setText(seatName(game_, game_.winningSeat()) + " wins on time");
        else
            state_->setText(stoneName(pos.outcome == Outcome::BlackWins ? Stone::Black : Stone::White) +
                (std::max(pos.captured[0], pos.captured[1]) >= 10 ? " wins by capture" : " wins by alignment"));
    } else if (game_.placingStone() == Stone::Empty)
        state_->setText(seatName(game_, game_.activeSeat()) + " chooses a color");
    else if (game_.phase() != Phase::Play)
        state_->setText(seatName(game_, game_.activeSeat()) + " places " + stoneName(game_.placingStone()));
    else {
        QString status = stoneName(pos.turn) + " to move";
        if (mode != Mode::Hotseat)
            status += "\n" + seatName(game_, game_.activeSeat());
        if (pos.pending != Stone::Empty)
            status += "\nLast chance to capture";
        state_->setText(status);
    }
    captures_->setText(QString("Captured stones\nBlack %1  ·  White %2").arg(pos.captured[0]).arg(pos.captured[1]));
    captures_->setVisible(pos.rules.captures);
    clock_->setVisible(visible.timed());
    if (visible.timed()) {
        const int spent = replay_ || visible.finished() ? 0 : elapsed();
        clock_->setText(QString("Match clocks\nP1 %1  ·  P2 %2")
            .arg(timeString(std::max(0, visible.remaining(0) - (visible.activeSeat() == 0 ? spent : 0))))
            .arg(timeString(std::max(0, visible.remaining(1) - (visible.activeSeat() == 1 ? spent : 0)))));
    }

    const auto searchMs = job_ != Job::None ? jobTimer_.elapsed() :
        (lastSearch_ ? lastSearch_->elapsed.count() : 0);
    aiTime_->setText(QString("AI time  %1 ms").arg(searchMs));
    if (lastSearch_) {
        QStringList variation;
        for (int i = 0; i < lastSearch_->variationLength; ++i)
            variation << cellName(lastSearch_->variation[i]);
        debug_->setText(QString("Depth %1 · %2 nodes\nScore %3\n%4")
            .arg(lastSearch_->depth).arg(lastSearch_->nodes).arg(lastSearch_->score).arg(variation.join(' ')));
    } else {
        debug_->setText("Search details appear after an AI move or hint.");
    }

    hintButton_->setVisible(mode == Mode::Hotseat);
    hintButton_->setEnabled(human && job_ == Job::None && game_.placingStone() != Stone::Empty);
    takeBlack_->setVisible(chooseColor);
    takeWhite_->setVisible(chooseColor);
    addStones_->setVisible(chooseColor &&
        game_.phase() == Phase::SecondChoice && game_.settings().opening == Opening::Swap2);
    playButton_->parentWidget()->setVisible(mode == Mode::Spectator);
    playButton_->setText(spectatorPlaying_ ? "Pause" : "Play");
    playButton_->setEnabled(!game_.finished() && !replay_);
    stepButton_->setEnabled(!game_.finished() && !replay_ && !spectatorPlaying_ && job_ == Job::None);
    previousButton_->setEnabled(replay_ ? replayIndex_ > 0 : game_.eventCount() > 0);
    nextButton_->setEnabled(replay_ && replayIndex_ < game_.eventCount());
    liveButton_->setEnabled(replay_.has_value());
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
    const int budget = game_.timed()
        ? std::min(searchBudget_, std::max(0, game_.remaining(game_.activeSeat()) - elapsed() - 20))
        : searchBudget_;
    try {
        worker_ = std::jthread([this, snapshot = game_, budget](std::stop_token stop) {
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
        if (decision.action.kind == ActionKind::Place &&
            game_.placementError(decision.action.cell).empty()) {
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
    const auto path = QFileDialog::getSaveFileName(this, "Save game", {}, "Gomoku game (*.gomoku);;All files (*)");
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
    const auto path = QFileDialog::getOpenFileName(this, "Open game", {}, "Gomoku game (*.gomoku);;All files (*)");
    if (path.isEmpty())
        return;
    QString error;
    try {
        if (auto game = loadRecord(path, error))
            startGame(std::move(game->session), game->elapsed);
        else
            setFeedback(error);
    } catch (const std::bad_alloc&) {
        setFeedback("There is not enough memory to open the game.");
    }
}

void Window::chooseGame() {
    QDialog dialog(this);
    dialog.setWindowTitle("New game");
    QFormLayout layout(&dialog);
    QComboBox mode(&dialog);
    mode.addItems({"Play the computer", "Two players", "AI vs. AI"});
    mode.setCurrentIndex(static_cast<int>(game_.settings().mode));
    layout.addRow("Mode", &mode);
    QComboBox human(&dialog);
    human.addItems({"First seat", "Second seat"});
    human.setCurrentIndex(game_.settings().humanSeat);
    layout.addRow("Your seat", &human);
    QComboBox opening(&dialog);
    opening.addItems({"Standard", "Pro", "Swap", "Swap2"});
    opening.setCurrentIndex(static_cast<int>(game_.settings().opening));
    layout.addRow("Opening", &opening);
    QComboBox clock(&dialog);
    clock.addItems({"Untimed", "5+0", "10+5"});
    clock.setCurrentIndex(static_cast<int>(game_.settings().time));
    layout.addRow("Match clock", &clock);

    const Rules rules = game_.settings().rules;
    QComboBox preset(&dialog);
    preset.addItems({"Project rules", "Custom"});
    preset.setCurrentIndex(rules == Rules{} ? 0 : 1);
    layout.addRow("Rules", &preset);
    QCheckBox captures("Captures and ten-stone win", &dialog);
    QCheckBox endgame("Captures can answer a line", &dialog);
    QCheckBox doubleThree("Forbid double-threes", &dialog);
    captures.setChecked(rules.captures);
    endgame.setChecked(rules.endgameCapture);
    doubleThree.setChecked(rules.doubleThree);
    layout.addRow(&captures);
    layout.addRow(&endgame);
    layout.addRow(&doubleThree);

    const auto update = [&] {
        human.setEnabled(mode.currentIndex() == static_cast<int>(Mode::Computer));
        clock.setEnabled(mode.currentIndex() != static_cast<int>(Mode::Spectator));
        const bool custom = preset.currentIndex() == 1;
        captures.setEnabled(custom);
        endgame.setEnabled(custom && captures.isChecked());
        doubleThree.setEnabled(custom);
    };
    connect(&mode, &QComboBox::currentIndexChanged, &dialog, update);
    connect(&preset, &QComboBox::currentIndexChanged, &dialog, update);
    connect(&captures, &QCheckBox::toggled, &dialog, update);
    update();

    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons.button(QDialogButtonBox::Ok)->setText("Start game");
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout.addRow(&buttons);
    if (dialog.exec() != QDialog::Accepted)
        return;

    Settings settings;
    settings.mode = static_cast<Mode>(mode.currentIndex());
    settings.opening = static_cast<Opening>(opening.currentIndex());
    settings.humanSeat = human.currentIndex();
    if (settings.mode != Mode::Spectator)
        settings.time = static_cast<TimeControl>(clock.currentIndex());
    if (preset.currentIndex() == 1)
        settings.rules = {captures.isChecked(), endgame.isChecked(), doubleThree.isChecked()};
    startGame(Session(settings));
}

} // namespace gomoku
