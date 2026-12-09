#pragma once

#include "ai/computer_player.hpp"
#include "core/session.hpp"

#include <QElapsedTimer>
#include <QWidget>
#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

class QLabel;
class QPushButton;
class QTableWidget;
class QTimer;

namespace gomoku {

class BoardWidget;

class Window : public QWidget {
  public:
    explicit Window(Settings initial = {}, int searchBudget = 450);
    ~Window() override;

  private:
    enum class Job : std::uint8_t { None, Move, Hint };

    Session game_;
    std::optional<Session> replay_;
    int replayIndex_ = 0;
    int searchBudget_;
    int carriedElapsed_ = 0;
    Cell hint_ = -1;
    bool spectatorPlaying_ = false;
    bool singleStep_ = false;
    QElapsedTimer turnTimer_;
    QElapsedTimer jobTimer_;
    QElapsedTimer spectacleTimer_;
    std::optional<SearchResult> lastSearch_;
    std::jthread worker_;
    std::mutex resultMutex_;
    std::optional<Decision> workerResult_;
    Job job_ = Job::None;

    BoardWidget* board_;
    QLabel* stateTag_;
    QLabel* state_;
    QLabel* stateDetail_;
    std::array<QLabel*, 2> playerStone_;
    std::array<QLabel*, 2> playerName_;
    std::array<QLabel*, 2> playerDetail_;
    QTableWidget* moves_;
    QLabel* moveCount_;
    QLabel* emptyMoves_;
    std::vector<int> moveEvents_;
    int listedEvents_ = 0;
    int highlightedMove_ = -1;
    QLabel* aiTime_;
    QLabel* feedback_;
    QLabel* debug_;
    QPushButton* hintButton_;
    QPushButton* takeBlack_;
    QPushButton* takeWhite_;
    QPushButton* addStones_;
    QPushButton* playButton_;
    QPushButton* stepButton_;
    QPushButton* previousButton_;
    QPushButton* nextButton_;
    QPushButton* liveButton_;
    QPushButton* rematchButton_;
    QTimer* pulse_;

    void buildUi();
    void tick();
    void refresh();
    void refreshMoves();
    void refreshPlayers(const Session& visible);
    void setFeedback(const QString& text);
    void startGame(const Session& game, int elapsed = 0);
    void chooseGame();
    void place(Cell cell);
    void perform(Action action);
    void startJob(Job kind);
    void cancelJob();
    void accept(Decision decision, Job kind);
    int elapsed() const;
    bool checkTimeout();
    void replayAt(int index);
    void returnToGame();
    void save();
    void load();
};

} // namespace gomoku
