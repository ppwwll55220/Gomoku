#include "game.h"
#include <algorithm>

Game::Game()
    : board(BOARD_SIZE, std::vector<int>(BOARD_SIZE, 0))
    , currentPlayer(1)
    , state(State::PLAYING)
    , mode(Mode::PVP)
    , lastRow(-1)
    , lastCol(-1)
{
}

bool Game::makeMove(int row, int col) {
    if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE)
        return false;
    if (board[row][col] != 0)
        return false;
    if (state != State::PLAYING)
        return false;

    board[row][col] = currentPlayer;
    history.push_back({row, col, currentPlayer});
    lastRow = row;
    lastCol = col;

    if (checkWin(row, col, currentPlayer)) {
        state = (currentPlayer == 1) ? State::BLACK_WIN : State::WHITE_WIN;
    } else if (isBoardFull()) {
        state = State::DRAW;
    } else {
        switchPlayer();
    }

    return true;
}

void Game::undoMove(int steps) {
    for (int i = 0; i < steps && !history.empty(); ++i) {
        Move m = history.back();
        history.pop_back();
        board[m.row][m.col] = 0;
        currentPlayer = m.color;
    }
    state = State::PLAYING;
    if (!history.empty()) {
        lastRow = history.back().row;
        lastCol = history.back().col;
    } else {
        lastRow = -1;
        lastCol = -1;
    }
}

bool Game::checkWin(int row, int col, int color) const {
    const int dirs[4][2] = {
        {0, 1},  // horizontal
        {1, 0},  // vertical
        {1, 1},  // diagonal
        {1, -1}  // anti-diagonal
    };

    for (const auto& d : dirs) {
        int count = 1;
        count += countDirection(row, col, d[0], d[1], color);
        count += countDirection(row, col, -d[0], -d[1], color);
        if (count >= 5)
            return true;
    }
    return false;
}

int Game::countDirection(int row, int col, int dRow, int dCol, int color) const {
    int count = 0;
    int r = row + dRow;
    int c = col + dCol;
    while (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE
           && board[r][c] == color) {
        ++count;
        r += dRow;
        c += dCol;
    }
    return count;
}

bool Game::isBoardFull() const {
    for (const auto& row : board) {
        for (int cell : row) {
            if (cell == 0)
                return false;
        }
    }
    return true;
}

void Game::reset() {
    for (auto& row : board)
        std::fill(row.begin(), row.end(), 0);
    history.clear();
    currentPlayer = 1;
    state = State::PLAYING;
    lastRow = -1;
    lastCol = -1;
}

int Game::getCell(int row, int col) const { return board[row][col]; }
int Game::getCurrentPlayer() const { return currentPlayer; }
State Game::getState() const { return state; }
Mode Game::getMode() const { return mode; }
void Game::setMode(Mode m) { mode = m; }
int Game::getLastRow() const { return lastRow; }
int Game::getLastCol() const { return lastCol; }
const std::vector<Move>& Game::getHistory() const { return history; }

void Game::switchPlayer() {
    currentPlayer = (currentPlayer == 1) ? 2 : 1;
}
