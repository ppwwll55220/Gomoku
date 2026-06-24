#ifndef BOARDWIDGET_H
#define BOARDWIDGET_H

#include <QWidget>
#include <QPixmap>
#include "game.h"

class BoardWidget : public QWidget {
    Q_OBJECT
public:
    explicit BoardWidget(QWidget *parent = nullptr);

    void setGame(const Game *game);
    void setShowLastMove(bool show);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

signals:
    void cellClicked(int row, int col);

private:
    const Game *game;
    bool showLastMove;

    // Double buffering
    QPixmap backgroundCache;
    void redrawBackgroundCache();

    // Hover tracking (desktop only; disabled on Android)
    int hoverRow;
    int hoverCol;

    int cellSize() const;
    int boardPixelSize() const;
    QPoint cellToPixel(int row, int col) const;
    QPoint pixelToCell(const QPoint &pos) const;
};

#endif // BOARDWIDGET_H
