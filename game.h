#ifndef GAME_H
#define GAME_H

#include <vector>

struct Move {
    int row;
    int col;
    int color; // 1=black 2=white
};

enum class Mode {
    PVP,
    PVC_RANDOM,
    PVC_SMART,
    PVC_HARD
};

enum class State {
    PLAYING,
    BLACK_WIN,
    WHITE_WIN,
    DRAW
};

class Game {
public:
    static const int BOARD_SIZE = 15;

    Game();

    bool makeMove(int row, int col);
    void undoMove(int steps = 2);
    bool checkWin(int row, int col, int color) const;
    bool isBoardFull() const;
    void reset();

    int getCell(int row, int col) const;
    int getCurrentPlayer() const;
    State getState() const;
    Mode getMode() const;
    void setMode(Mode mode);

    int getLastRow() const;
    int getLastCol() const;
    const std::vector<Move>& getHistory() const;

private:
    std::vector<std::vector<int>> board;
    std::vector<Move> history;
    int currentPlayer; // 1=black 2=white
    State state;
    Mode mode;
    int lastRow;
    int lastCol;

    void switchPlayer();
    int countDirection(int row, int col, int dRow, int dCol, int color) const;
};

#endif // GAME_H
