#pragma once

#include "core/board.hpp"

#include <QRectF>
#include <QWidget>
#include <functional>

class QPainter;
class QPixmap;

namespace gomoku {

class Session;

class BoardWidget : public QWidget {
  public:
    explicit BoardWidget(QWidget* parent);
    void display(const Session& game, Cell hint, bool enabled);
    void resetCursor();
    static QPixmap stonePixmap(Stone color, int size);

    std::function<void(Cell)> choose;

  protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent*) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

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

    QRectF panel() const;
    QRectF intersections() const;
    QPointF point(Cell cell) const;
    Cell hit(QPointF cursor) const;
    void drawWinningLines(QPainter& painter, const Board& board, Stone winner) const;
    static void drawStone(QPainter& painter, QPointF at, qreal radius, Stone color);
};

} // namespace gomoku
