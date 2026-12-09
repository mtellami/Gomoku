#include "ui/board_widget.hpp"

#include "core/session.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace gomoku {

BoardWidget::BoardWidget(QWidget* parent) : QWidget(parent) {
    setObjectName("board");
    setAccessibleName("Gomoku board");
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(360, 360);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void BoardWidget::display(const Session& game, Cell hint, bool enabled) {
    const auto key = game.position().board.key();
    const auto placing = game.placingStone();
    if (game_ != &game || key_ != key || lastMove_ != game.lastMove() || placing_ != placing ||
        hint_ != hint || enabled_ != enabled) {
        game_ = &game;
        key_ = key;
        lastMove_ = game.lastMove();
        placing_ = placing;
        hint_ = hint;
        enabled_ = enabled;
        update();
    }
}

void BoardWidget::resetCursor() {
    cursor_ = center;
    hover_ = -1;
    update();
}

void BoardWidget::paintEvent(QPaintEvent*) {
    if (!game_)
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF wood = panel();
    QLinearGradient gradient(wood.topLeft(), wood.bottomRight());
    gradient.setColorAt(0, QColor("#d8b17a"));
    gradient.setColorAt(1, QColor("#cba268"));
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(wood, 14, 14);

    const QRectF grid = intersections();
    const qreal spacing = grid.width() / (side - 1);
    const QColor gridColor("#9a7a50");
    QFont font = painter.font();
    font.setPixelSize(std::max(9, static_cast<int>(spacing * .36)));
    painter.setFont(font);
    for (int i = 0; i < side; ++i) {
        const qreal x = grid.left() + i * spacing;
        const qreal y = grid.top() + i * spacing;
        painter.setPen(QPen(gridColor, .9));
        painter.drawLine(QPointF(x, grid.top()), QPointF(x, grid.bottom()));
        painter.drawLine(QPointF(grid.left(), y), QPointF(grid.right(), y));
        painter.setPen(QColor("#654e33"));
        painter.drawText(QRectF(x - spacing / 2, grid.bottom() + spacing * .18, spacing, spacing),
                         Qt::AlignCenter, QString(QChar('A' + i)));
        painter.drawText(QRectF(grid.left() - spacing * 1.35, y - spacing / 2, spacing, spacing),
                         Qt::AlignCenter, QString::number(side - i));
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#725239"));
    for (int row : {3, 9, 15})
        for (int col : {3, 9, 15})
            painter.drawEllipse(point(row * side + col), spacing * .09, spacing * .09);

    const Position& position = game_->position();
    const Board& board = position.board;
    if (position.outcome == Outcome::BlackWins || position.outcome == Outcome::WhiteWins) {
        const auto winner = position.outcome == Outcome::BlackWins ? Stone::Black : Stone::White;
        if (position.captured[color(winner)] < 10)
            drawWinningLines(painter, board, winner);
    }
    for (Cell cell = 0; cell < area; ++cell) {
        if (board.at(cell) != Stone::Empty)
            drawStone(painter, point(cell), spacing * .42, board.at(cell));
    }
    if (game_->lastMove() >= 0) {
        const auto at = point(game_->lastMove());
        painter.setPen(QPen(QColor("#765423"), .7));
        painter.setBrush(QColor("#f6bf62"));
        painter.drawEllipse(at, spacing * .115, spacing * .115);
    }
    if (hint_ >= 0) {
        painter.setPen(QPen(QColor("#24684e"), 2.5, Qt::DashLine));
        painter.setBrush(QColor(81, 173, 134, 95));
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
            QPen focus(QColor("#24684e"), 2);
            painter.setPen(focus);
            painter.setBrush(Qt::NoBrush);
            const QPointF at = point(cursor_);
            painter.drawRoundedRect(QRectF(at.x() - spacing / 2, at.y() - spacing / 2, spacing, spacing), 4,
                                    4);
        }
    }
}

void BoardWidget::mouseMoveEvent(QMouseEvent* event) {
    keyboard_ = false;
    hover_ = hit(event->position());
    update();
}

void BoardWidget::mousePressEvent(QMouseEvent* event) {
    if (!enabled_ || event->button() != Qt::LeftButton)
        return;
    const Cell cell = hit(event->position());
    if (cell >= 0) {
        cursor_ = cell;
        if (choose)
            choose(cell);
    }
}

void BoardWidget::leaveEvent(QEvent*) {
    hover_ = -1;
    update();
}

void BoardWidget::focusInEvent(QFocusEvent* event) {
    QWidget::focusInEvent(event);
    update();
}

void BoardWidget::focusOutEvent(QFocusEvent* event) {
    QWidget::focusOutEvent(event);
    update();
}

void BoardWidget::keyPressEvent(QKeyEvent* event) {
    if (!enabled_) {
        QWidget::keyPressEvent(event);
        return;
    }
    keyboard_ = true;
    int row = cursor_ / side;
    int col = cursor_ % side;
    switch (event->key()) {
    case Qt::Key_Left:
        --col;
        break;
    case Qt::Key_Right:
        ++col;
        break;
    case Qt::Key_Up:
        --row;
        break;
    case Qt::Key_Down:
        ++row;
        break;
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

QRectF BoardWidget::panel() const {
    const qreal dimension = std::min(width(), height());
    return QRectF((width() - dimension) / 2, 0, dimension, dimension);
}

QRectF BoardWidget::intersections() const {
    const QRectF rect = panel();
    return rect.adjusted(rect.width() * .07, rect.height() * .05, -rect.width() * .07, -rect.height() * .09);
}

QPointF BoardWidget::point(Cell cell) const {
    const QRectF rect = intersections();
    const qreal spacing = rect.width() / (side - 1);
    const int row = cell / side;
    const int column = cell % side;
    return {rect.left() + column * spacing, rect.top() + row * spacing};
}

Cell BoardWidget::hit(QPointF cursor) const {
    const QRectF rect = intersections();
    const qreal spacing = rect.width() / (side - 1);
    const qreal x = (cursor.x() - rect.left()) / spacing;
    const qreal y = (cursor.y() - rect.top()) / spacing;
    const int row = qRound(y);
    const int col = qRound(x);
    return onBoard(row, col) && std::abs(x - col) <= .47 && std::abs(y - row) <= .47 ? row * side + col : -1;
}

void BoardWidget::drawWinningLines(QPainter& painter, const Board& board, Stone winner) const {
    const qreal spacing = intersections().width() / (side - 1);
    painter.setPen(QPen(QColor("#ffc15b"), spacing * .23, Qt::SolidLine, Qt::RoundCap));
    constexpr std::array directions{QPoint(1, 0), QPoint(0, 1), QPoint(1, 1), QPoint(-1, 1)};
    const auto matches = [&](QPoint grid) {
        return onBoard(grid.y(), grid.x()) && board.at(grid.y() * side + grid.x()) == winner;
    };
    for (Cell cell = 0; cell < area; ++cell) {
        if (board.at(cell) != winner)
            continue;
        const QPoint start(cell % side, cell / side);
        for (const QPoint direction : directions) {
            if (matches(start - direction))
                continue;
            QPoint end = start;
            while (matches(end + direction))
                end += direction;
            if (std::max(std::abs(end.x() - start.x()), std::abs(end.y() - start.y())) >= 4)
                painter.drawLine(point(cell), point(end.y() * side + end.x()));
        }
    }
}

QPixmap BoardWidget::stonePixmap(Stone color, int size) {
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    drawStone(painter, QPointF(size / 2., size / 2.), size * .43, color);
    return pixmap;
}

void BoardWidget::drawStone(QPainter& painter, QPointF at, qreal radius, Stone color) {
    const bool black = color == Stone::Black;
    const QPointF shadowCenter = at + QPointF(0, radius * .26);
    QRadialGradient shadow(shadowCenter, radius * 1.18);
    shadow.setColorAt(.6, QColor(30, 22, 14, 155));
    shadow.setColorAt(1, Qt::transparent);
    painter.setPen(Qt::NoPen);
    painter.setBrush(shadow);
    painter.drawEllipse(shadowCenter, radius * 1.18, radius * 1.18);
    QRadialGradient fill(at - QPointF(radius * .3, radius * .35), radius * 1.45);
    fill.setColorAt(0, QColor(black ? "#535353" : "#fffef8"));
    fill.setColorAt(1, QColor(black ? "#101110" : "#d4d1c4"));
    painter.setPen(QPen(QColor(black ? "#676761" : "#f1ebdc"), .6));
    painter.setBrush(fill);
    painter.drawEllipse(at, radius, radius);
}

} // namespace gomoku
