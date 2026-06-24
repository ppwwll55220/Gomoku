#include "boardwidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QResizeEvent>
#include <algorithm>

BoardWidget::BoardWidget(QWidget *parent)
    : QWidget(parent)
    , game(nullptr)
    , showLastMove(true)
    , hoverRow(-1)
    , hoverCol(-1)
{
#ifdef Q_OS_ANDROID
    setMinimumSize(300, 300);   // phone screens are smaller
#else
    setMinimumSize(500, 500);
    setMouseTracking(true);     // hover only works with a mouse cursor
#endif
}

void BoardWidget::setGame(const Game *g) { game = g; }
void BoardWidget::setShowLastMove(bool show) { showLastMove = show; }

int BoardWidget::cellSize() const {
    int w = width() - 2 * 30;
    int h = height() - 2 * 30;
    return std::min(w, h) / (Game::BOARD_SIZE - 1);
}

int BoardWidget::boardPixelSize() const {
    return cellSize() * (Game::BOARD_SIZE - 1);
}

QPoint BoardWidget::cellToPixel(int row, int col) const {
    int cs = cellSize();
    int offsetX = (width() - boardPixelSize()) / 2;
    int offsetY = (height() - boardPixelSize()) / 2;
    return QPoint(offsetX + col * cs, offsetY + row * cs);
}

QPoint BoardWidget::pixelToCell(const QPoint &pos) const {
    int cs = cellSize();
    int offsetX = (width() - boardPixelSize()) / 2;
    int offsetY = (height() - boardPixelSize()) / 2;

#ifdef Q_OS_ANDROID
    // Wider snap radius for finger touch
    int snap = cs / 2 + 6;
#else
    int snap = cs / 2;
#endif

    int col = (pos.x() - offsetX + snap) / cs;
    int row = (pos.y() - offsetY + snap) / cs;

    return QPoint(col, row);
}

// ========== BACKGROUND CACHE ==========

void BoardWidget::redrawBackgroundCache() {
    int w = width();
    int h = height();
    if (w <= 0 || h <= 0) return;

    // High-DPI: render at physical pixel size
    qreal dpr = devicePixelRatioF();
    QSize physicalSize(qRound(w * dpr), qRound(h * dpr));
    backgroundCache = QPixmap(physicalSize);
    backgroundCache.setDevicePixelRatio(dpr);
    backgroundCache.fill(Qt::transparent);

    QPainter painter(&backgroundCache);
    painter.setRenderHint(QPainter::Antialiasing);

    int cs = cellSize();
    int bps = boardPixelSize();
    int offsetX = (w - bps) / 2;
    int offsetY = (h - bps) / 2;

    // Board background
    painter.fillRect(QRect(0, 0, w, h), QColor(220, 180, 120));

    // Grid lines
    QPen gridPen(QColor(40, 40, 40), 1);
    painter.setPen(gridPen);
    for (int i = 0; i < Game::BOARD_SIZE; ++i) {
        int x = offsetX + i * cs;
        int y = offsetY + i * cs;
        painter.drawLine(offsetX, y, offsetX + bps, y);
        painter.drawLine(x, offsetY, x, offsetY + bps);
    }

    // Star points
    const int starPoints[][2] = {
        {3, 3}, {3, 7}, {3, 11},
        {7, 3}, {7, 7}, {7, 11},
        {11, 3}, {11, 7}, {11, 11}
    };
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(40, 40, 40));
    for (const auto& sp : starPoints) {
        QPoint p = cellToPixel(sp[0], sp[1]);
        painter.drawEllipse(p, 3, 3);
    }
}

void BoardWidget::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    redrawBackgroundCache();
}

// ========== PAINT ==========

void BoardWidget::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // 1. Draw cached static background
    if (backgroundCache.isNull()) {
        redrawBackgroundCache();
    }
    if (!backgroundCache.isNull()) {
        painter.drawPixmap(0, 0, backgroundCache);
    }

    int cs = cellSize();
    if (!game) return;

    // 2. Draw stones
    for (int r = 0; r < Game::BOARD_SIZE; ++r) {
        for (int c = 0; c < Game::BOARD_SIZE; ++c) {
            int cell = game->getCell(r, c);
            if (cell == 0) continue;

            QPoint p = cellToPixel(r, c);
            int radius = cs / 2 - 2;

            if (cell == 1) {
                QRadialGradient grad(p.x() - radius * 0.3, p.y() - radius * 0.3, radius);
                grad.setColorAt(0, QColor(100, 100, 100));
                grad.setColorAt(1, Qt::black);
                painter.setBrush(grad);
            } else {
                QRadialGradient grad(p.x() - radius * 0.3, p.y() - radius * 0.3, radius);
                grad.setColorAt(0, Qt::white);
                grad.setColorAt(1, QColor(180, 180, 180));
                painter.setBrush(grad);
            }
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(p, radius, radius);
        }
    }

    // 3. Last move marker
    if (showLastMove && game->getLastRow() >= 0) {
        int lr = game->getLastRow();
        int lc = game->getLastCol();
        if (game->getCell(lr, lc) != 0) {
            QPoint p = cellToPixel(lr, lc);
            int r = cs / 2 - 2;
            painter.setPen(QPen(Qt::red, 2));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(p, r, r);
        }
    }

    // 4. Hover ghost piece (desktop only; hoverRow/Col stay -1 on Android)
    if (hoverRow >= 0 && hoverCol >= 0
        && hoverRow < Game::BOARD_SIZE && hoverCol < Game::BOARD_SIZE
        && game->getCell(hoverRow, hoverCol) == 0
        && game->getState() == State::PLAYING) {

        QPoint p = cellToPixel(hoverRow, hoverCol);
        int radius = cs / 2 - 2;

        painter.setOpacity(0.35);
        if (game->getCurrentPlayer() == 1) {
            QRadialGradient grad(p.x() - radius * 0.3, p.y() - radius * 0.3, radius);
            grad.setColorAt(0, QColor(100, 100, 100));
            grad.setColorAt(1, Qt::black);
            painter.setBrush(grad);
        } else {
            QRadialGradient grad(p.x() - radius * 0.3, p.y() - radius * 0.3, radius);
            grad.setColorAt(0, Qt::white);
            grad.setColorAt(1, QColor(180, 180, 180));
            painter.setBrush(grad);
        }
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(p, radius, radius);
        painter.setOpacity(1.0);
    }
}

// ========== MOUSE EVENTS ==========

void BoardWidget::mouseReleaseEvent(QMouseEvent *event) {
    if (!game || game->getState() != State::PLAYING) return;

    QPoint cell = pixelToCell(event->pos());
    int col = cell.x();
    int row = cell.y();

    if (row >= 0 && row < Game::BOARD_SIZE && col >= 0 && col < Game::BOARD_SIZE) {
        if (game->getCell(row, col) == 0) {
            emit cellClicked(row, col);
        }
    }
}

void BoardWidget::mouseMoveEvent(QMouseEvent *event) {
#ifdef Q_OS_ANDROID
    Q_UNUSED(event);
    return;  // no hover on touch-only devices
#endif
    QPoint cell = pixelToCell(event->pos());
    int newRow = cell.y();
    int newCol = cell.x();

    if (newRow >= 0 && newRow < Game::BOARD_SIZE
        && newCol >= 0 && newCol < Game::BOARD_SIZE) {
        if (newRow != hoverRow || newCol != hoverCol) {
            hoverRow = newRow;
            hoverCol = newCol;
            update();
        }
    } else {
        if (hoverRow != -1 || hoverCol != -1) {
            hoverRow = -1;
            hoverCol = -1;
            update();
        }
    }
}
