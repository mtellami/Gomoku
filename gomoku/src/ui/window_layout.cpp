#include "ui/window.hpp"

#include "ui/board_widget.hpp"

#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace gomoku {
namespace {

QPushButton* button(const QString& label, const char* name, QWidget* parent) {
    auto* control = new QPushButton(label, parent);
    control->setObjectName(QString::fromLatin1(name));
    return control;
}

} // namespace

void Window::buildUi() {
    setWindowTitle("Gomoku");
    setObjectName("surface");
    resize(1152, 720);
    setMinimumSize(720, 540);
    setStyleSheet(R"(
        QWidget#surface, QWidget#header { background: #171916; }
        QWidget#header { border-bottom: 1px solid #262824; }
        QLabel, QPushButton, QTableWidget { color: #e8e6df; font-size: 13px; }
        QLabel#title { font-size: 21px; font-weight: 700; }
        QWidget#gameBanner { background: #1d382e; border: 1px solid #2d5142; border-radius: 12px; }
        QLabel#stateTag, QLabel#movesTitle { font-size: 11px; font-weight: 700; }
        QLabel#stateTag, QLabel#stateDetail { color: #b2d2c2; }
        QLabel#feedback { color: #f6a395; }
        QLabel#state { font-size: 23px; font-weight: 700; }
        QWidget#card { background: #21231f; border-radius: 11px; }
        QLabel#playerName { font-weight: 600; }
        QLabel#playerDetail, QLabel#movesTitle, QLabel#moveCount, QLabel#emptyMoves,
        QLabel#aiTime, QLabel#debug, QPushButton#debugToggle { color: #aeafa5; }
        QTableWidget { background: transparent; border: none; outline: none; }
        QScrollBar:vertical { background: #21231f; width: 8px; margin: 0; }
        QScrollBar::handle:vertical { background: #4c534b; border-radius: 4px; min-height: 24px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }
        QPushButton { border: 1px solid #373a34; border-radius: 8px; background: #242622;
                      min-height: 32px; padding: 0 12px; }
        QPushButton:hover, QPushButton:checked { background: #30352e; }
        QPushButton:focus { border-color: #83c9aa; }
        QPushButton:disabled { color: #8d9186; background: #20221f; border-color: #2e312b; }
        QPushButton#newGame, QPushButton#rematch { background: #51ad86; color: #102019;
                                                 border-color: transparent; font-weight: 700; }
        QPushButton#newGame:hover, QPushButton#rematch:hover { background: #68be99; }
        QPushButton#newGame:focus, QPushButton#rematch:focus { border-color: #c0f2da; }
        QPushButton#debugToggle { background: transparent; border-color: transparent;
                                  text-align: left; padding: 0 5px; min-height: 26px; }
        QPushButton#debugToggle:hover, QPushButton#debugToggle:checked { background: #30352e; }
        QPushButton#debugToggle:focus { border-color: #83c9aa; }
    )");

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* header = new QWidget(this);
    header->setObjectName("header");
    auto* top = new QHBoxLayout(header);
    top->setContentsMargins(32, 2, 32, 2);
    top->setSpacing(9);
    auto* logo = new QLabel(header);
    logo->setPixmap(BoardWidget::stonePixmap(Stone::Black, 23));
    auto* title = new QLabel("Gomoku", header);
    title->setObjectName("title");
    auto* newGame = button("New game", "newGame", header);
    auto* loadButton = button("Open", "load", header);
    auto* saveButton = button("Save", "save", header);
    top->addWidget(logo);
    top->addWidget(title);
    top->addStretch();
    top->addWidget(loadButton);
    top->addWidget(saveButton);
    top->addWidget(newGame);
    layout->addWidget(header);

    auto* body = new QHBoxLayout;
    body->setContentsMargins(32, 20, 32, 17);
    body->setSpacing(25);
    board_ = new BoardWidget(this);
    body->addWidget(board_, 8);

    auto* sidebar = new QWidget(this);
    auto* status = new QVBoxLayout(sidebar);
    status->setContentsMargins(0, 0, 0, 0);
    status->setSpacing(14);
    body->addWidget(sidebar, 5);
    layout->addLayout(body, 1);

    auto* gamePanel = new QWidget(sidebar);
    gamePanel->setObjectName("gameBanner");
    auto* stats = new QVBoxLayout(gamePanel);
    stats->setContentsMargins(17, 16, 17, 16);
    stats->setSpacing(4);
    stateTag_ = new QLabel(gamePanel);
    stateTag_->setObjectName("stateTag");
    state_ = new QLabel(gamePanel);
    state_->setObjectName("state");
    state_->setWordWrap(true);
    stateDetail_ = new QLabel(gamePanel);
    stateDetail_->setObjectName("stateDetail");
    stateDetail_->setWordWrap(true);
    feedback_ = new QLabel(gamePanel);
    feedback_->setObjectName("feedback");
    feedback_->setWordWrap(true);
    for (auto* item : {stateTag_, state_, stateDetail_, feedback_})
        stats->addWidget(item);
    status->addWidget(gamePanel);

    auto* players = new QHBoxLayout;
    players->setSpacing(9);
    for (int i = 0; i < 2; ++i) {
        auto* card = new QWidget(sidebar);
        card->setObjectName("card");
        auto* player = new QHBoxLayout(card);
        player->setContentsMargins(10, 9, 10, 9);
        player->setSpacing(8);
        playerStone_[i] = new QLabel(card);
        playerStone_[i]->setPixmap(BoardWidget::stonePixmap(i == 0 ? Stone::Black : Stone::White, 25));
        auto* summary = new QVBoxLayout;
        summary->setSpacing(1);
        playerName_[i] = new QLabel(card);
        playerName_[i]->setObjectName("playerName");
        playerDetail_[i] = new QLabel(card);
        playerDetail_[i]->setObjectName("playerDetail");
        summary->addWidget(playerName_[i]);
        summary->addWidget(playerDetail_[i]);
        player->addWidget(playerStone_[i]);
        player->addLayout(summary, 1);
        players->addWidget(card, 1);
    }
    status->addLayout(players);

    auto* history = new QWidget(sidebar);
    history->setObjectName("card");
    auto* moveLayout = new QVBoxLayout(history);
    moveLayout->setContentsMargins(13, 12, 13, 12);
    moveLayout->setSpacing(7);
    auto* moveHeader = new QHBoxLayout;
    auto* movesTitle = new QLabel("MOVES", history);
    movesTitle->setObjectName("movesTitle");
    moveCount_ = new QLabel(history);
    moveCount_->setObjectName("moveCount");
    moveHeader->addWidget(movesTitle);
    moveHeader->addStretch();
    moveHeader->addWidget(moveCount_);
    moveLayout->addLayout(moveHeader);
    emptyMoves_ = new QLabel("No moves yet", history);
    emptyMoves_->setObjectName("emptyMoves");
    emptyMoves_->setAlignment(Qt::AlignCenter);
    moveLayout->addWidget(emptyMoves_, 1);
    moves_ = new QTableWidget(0, 2, history);
    moves_->setAccessibleName("Move history");
    moves_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    moves_->setSelectionMode(QAbstractItemView::NoSelection);
    moves_->setShowGrid(false);
    moves_->setIconSize(QSize(13, 13));
    moves_->setMinimumHeight(44);
    moves_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    moves_->horizontalHeader()->hide();
    moves_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    moves_->verticalHeader()->hide();
    moves_->verticalHeader()->setDefaultSectionSize(23);
    moveLayout->addWidget(moves_, 1);
    status->addWidget(history, 1);

    auto* replayLayout = new QHBoxLayout;
    replayLayout->setSpacing(8);
    previousButton_ = button("Back", "replayBack", sidebar);
    nextButton_ = button("Next", "replayNext", sidebar);
    liveButton_ = button("Live", "replayLive", sidebar);
    for (auto* control : {previousButton_, nextButton_, liveButton_})
        replayLayout->addWidget(control, 1);
    status->addLayout(replayLayout);

    auto* gameActions = new QHBoxLayout;
    gameActions->setSpacing(8);
    hintButton_ = button("Suggest move", "hint", sidebar);
    rematchButton_ = button("Rematch", "rematch", sidebar);
    takeBlack_ = button("Take Black", "takeBlack", sidebar);
    takeWhite_ = button("Take White", "takeWhite", sidebar);
    for (auto* control : {hintButton_, takeBlack_, takeWhite_, rematchButton_})
        gameActions->addWidget(control, 1);
    status->addLayout(gameActions);
    addStones_ = button("Add two stones", "addStones", sidebar);
    status->addWidget(addStones_);

    auto* spectator = new QWidget(sidebar);
    auto* viewing = new QHBoxLayout(spectator);
    viewing->setContentsMargins(0, 0, 0, 0);
    viewing->setSpacing(8);
    playButton_ = button("Play", "spectatorPlay", spectator);
    stepButton_ = button("Step", "spectatorStep", spectator);
    viewing->addWidget(playButton_, 1);
    viewing->addWidget(stepButton_, 1);
    status->addWidget(spectator);

    auto* engine = new QWidget(sidebar);
    engine->setObjectName("card");
    auto* engineLayout = new QVBoxLayout(engine);
    engineLayout->setContentsMargins(9, 4, 13, 4);
    engineLayout->setSpacing(3);
    auto* engineHeader = new QHBoxLayout;
    auto* debugButton = button("Engine", "debugToggle", engine);
    debugButton->setAccessibleName("Engine search details");
    debugButton->setToolTip("Show search details");
    debugButton->setCheckable(true);
    aiTime_ = new QLabel(engine);
    aiTime_->setObjectName("aiTime");
    aiTime_->setAccessibleName("AI search time");
    engineHeader->addWidget(debugButton, 1);
    engineHeader->addWidget(aiTime_);
    engineLayout->addLayout(engineHeader);
    debug_ = new QLabel(engine);
    debug_->setObjectName("debug");
    debug_->setWordWrap(true);
    debug_->setVisible(false);
    connect(debugButton, &QPushButton::toggled, debug_, &QLabel::setVisible);
    engineLayout->addWidget(debug_);
    status->addWidget(engine);

    connect(newGame, &QPushButton::clicked, this, [this] { chooseGame(); });
    connect(loadButton, &QPushButton::clicked, this, [this] { load(); });
    connect(saveButton, &QPushButton::clicked, this, [this] { save(); });
}

} // namespace gomoku
