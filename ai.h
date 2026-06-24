#ifndef AI_H
#define AI_H

#include "game.h"
#include <utility>
#include <random>
#include <vector>
#include <chrono>

// 置换表条目
struct TTEntry {
    uint64_t hash = 0;
    int depth = -1;
    int flag = 0; // 0=精确值, 1=下界, 2=上界
    int value = 0;
    std::pair<int, int> bestMove = {-1, -1};
};

class AI {
public:
    AI();
    std::pair<int, int> getMove(const Game& game, Mode mode);

private:
    std::mt19937 rng;
    std::mt19937_64 rng64;

    // --- 难度分级引擎 ---
    std::pair<int, int> getRandomMove(const Game& game);
    std::pair<int, int> iterativeDeepening(const Game& game, int maxTimeMs);

    // --- 核心评估函数 ---
    int evaluatePosition(const Game& game, int row, int col, int color) const;
    int quickEval(const Game& game, int aiColor) const;

    // 严谨的五子棋分值梯度（重新设计以强化防守与主动进攻）
    static const int SCORE_WIN      = 10000000;
    static const int SCORE_DOUBLE_3_4 = 2000000; // 双活三、冲四活三等绝杀阵型
    static const int SCORE_LIVE_4   = 1000000;
    static const int SCORE_DEAD_4   = 100000;
    static const int SCORE_LIVE_3   = 80000;     // 必须高于对手的非致命布局
    static const int SCORE_DEAD_3   = 10000;
    static const int SCORE_LIVE_2   = 1000;
    static const int SCORE_DEAD_2   = 100;
    static const int INF            = 100000000;

    // --- 引擎核心架构 ---
    uint64_t zobristTable[Game::BOARD_SIZE][Game::BOARD_SIZE][2];
    std::vector<TTEntry> TT;
    void initZobrist();
    uint64_t computeHash(const Game& game) const;

    std::chrono::steady_clock::time_point searchStartTime;
    int searchMaxTimeMs;
    int searchNodeCount;
    bool timeOut;

    int minimax(Game& game, int depth, int alpha, int beta, bool maximizing, int aiColor, uint64_t hash);
    std::vector<std::pair<int, int>> getCandidateMoves(const Game& game) const;

    struct Scan {
        int count = 0;
        bool hasGap = false;
        bool openEnd = false;
    };
    Scan scanOneWay(const Game& game, int row, int col, int dRow, int dCol, int color, bool gapAllowed) const;
};

#endif // AI_H