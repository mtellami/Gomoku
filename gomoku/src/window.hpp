#pragma once

#include "session.hpp"

#include <QElapsedTimer>
#include <QWidget>
#include <mutex>
#include <optional>
#include <thread>

class QLabel;
class QPushButton;
class QTimer;

namespace gomoku {

class BoardWidget;

class Window : public QWidget {
public:
    explicit Window(Settings initial = {}, int searchBudget = 450);
    ~Window() override;

private:
    enum class Job { None, Move, Hint };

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
    QLabel* state_;
    QLabel* captures_;
    QLabel* clock_;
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
    QPushButton* saveButton_;
    QTimer* pulse_;

    void tick();
    void refresh();
    void setFeedback(const QString& text);
    void startGame(Session game, int elapsed = 0);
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
