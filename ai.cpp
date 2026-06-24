#include "ai.h"
#include <algorithm>
#include <cmath>

AI::AI() : rng64(12345) {
    // std::random_device may throw on some Android NDK versions.
    // Fall back to a time-based seed if random_device fails.
    try {
        std::random_device rd;
        rng.seed(rd());
    } catch (const std::exception&) {
        rng.seed(static_cast<unsigned>(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    }
    initZobrist();
#ifdef Q_OS_ANDROID
    TT.resize(1 << 18);  // 256K entries ≈ 8 MB — safe for mobile
#else
    TT.resize(1 << 22);  // 4M entries ≈ 128 MB — desktop only
#endif
}

void AI::initZobrist() {
    for (int r = 0; r < Game::BOARD_SIZE; ++r) {
        for (int c = 0; c < Game::BOARD_SIZE; ++c) {
            zobristTable[r][c][0] = rng64();
            zobristTable[r][c][1] = rng64();
        }
    }
}

uint64_t AI::computeHash(const Game& game) const {
    uint64_t hash = 0;
    for (int r = 0; r < Game::BOARD_SIZE; ++r) {
        for (int c = 0; c < Game::BOARD_SIZE; ++c) {
            int cell = game.getCell(r, c);
            if (cell != 0) hash ^= zobristTable[r][c][cell - 1];
        }
    }
    return hash;
}

std::pair<int, int> AI::getMove(const Game& game, Mode mode) {
    if (mode == Mode::PVC_RANDOM) {
        return getRandomMove(game);
    } else if (mode == Mode::PVC_SMART) {
        return iterativeDeepening(game, 300);
    }
    return iterativeDeepening(game, 1500); // 困难模式：1.5秒全算力进攻
}

// ========== 简单难度 (Easy) ==========
std::pair<int, int> AI::getRandomMove(const Game& game) {
    auto candidates = getCandidateMoves(game);
    if (candidates.empty()) return {7, 7};

    int aiColor = game.getCurrentPlayer();
    int oppColor = (aiColor == 1) ? 2 : 1;

    for (auto pos : candidates) {
        if (evaluatePosition(game, pos.first, pos.second, aiColor) >= SCORE_WIN) return pos;
        if (evaluatePosition(game, pos.first, pos.second, oppColor) >= SCORE_WIN) return pos;
        if (evaluatePosition(game, pos.first, pos.second, aiColor) >= SCORE_LIVE_4) return pos;
        if (evaluatePosition(game, pos.first, pos.second, oppColor) >= SCORE_LIVE_4) return pos;
    }

    std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
    return candidates[dist(rng)];
}

// ========== 困难/中等 迭代加深引擎 ==========
std::pair<int, int> AI::iterativeDeepening(const Game& game, int maxTimeMs) {
    searchStartTime = std::chrono::steady_clock::now();
    searchMaxTimeMs = maxTimeMs;
    searchNodeCount = 0;
    timeOut = false;

    uint64_t baseHash = computeHash(game);
    int aiColor = game.getCurrentPlayer();
    int oppColor = (aiColor == 1) ? 2 : 1;

    auto candidates = getCandidateMoves(game);
    if (candidates.empty()) return {7, 7};

    // --- 阶段1：绝对防御与绝杀（零层拦截，修复不防三子连珠问题） ---
    std::pair<int, int> playFive = {-1, -1};
    std::pair<int, int> blockFive = {-1, -1};
    std::pair<int, int> playLiveFour = {-1, -1};
    std::pair<int, int> blockLiveFour = {-1, -1};

    for (auto pos : candidates) {
        int myScore = evaluatePosition(game, pos.first, pos.second, aiColor);
        int oppScore = evaluatePosition(game, pos.first, pos.second, oppColor);
        if (myScore >= SCORE_WIN) playFive = pos;
        if (oppScore >= SCORE_WIN) blockFive = pos;
        if (myScore >= SCORE_LIVE_4) playLiveFour = pos;
        if (oppScore >= SCORE_LIVE_4) blockLiveFour = pos;
    }

    // 绝对优先级：自己能赢 > 堵对面赢 > 自己造绝对活四/双活三 > 堵对面绝对活四/双活三
    if (playFive.first != -1) return playFive;
    if (blockFive.first != -1) return blockFive;
    if (playLiveFour.first != -1) return playLiveFour;
    if (blockLiveFour.first != -1) return blockLiveFour;

    // --- 阶段2：迭代加深深搜 ---
    std::pair<int, int> bestMoveOverall = candidates[0];

    for (int depth = 2; depth <= 12; depth += 2) {
        int alpha = -INF;
        int beta = INF;
        int currentBestVal = -INF;
        std::pair<int, int> currentBestMove = bestMoveOverall;

        std::vector<std::pair<int, std::pair<int, int>>> scoredMoves;
        for (auto pos : candidates) {
            int myScore = evaluatePosition(game, pos.first, pos.second, aiColor);
            int oppScore = evaluatePosition(game, pos.first, pos.second, oppColor);

            int score = 0;
            if (myScore >= SCORE_LIVE_4) score = 10000000;
            else if (oppScore >= SCORE_LIVE_4) score = 5000000;
            else if (myScore >= SCORE_DEAD_4) score = 1000000;
            else if (oppScore >= SCORE_DEAD_4) score = 500000;
            else score = myScore * 2 + oppScore;

            if (pos == bestMoveOverall) score += 50000000; // 将之前算出的最佳路径置顶
            score += 14 - (std::abs(pos.first - 7) + std::abs(pos.second - 7)); // 偏好中心
            scoredMoves.push_back({score, pos});
        }
        std::sort(scoredMoves.begin(), scoredMoves.end(),
                  [](const auto& a, const auto& b) { return a.first > b.first; });

        if (scoredMoves.size() > 20) scoredMoves.resize(20);

        for (auto& item : scoredMoves) {
            auto pos = item.second;
            Game sim = game;
            sim.makeMove(pos.first, pos.second);
            uint64_t nextHash = baseHash ^ zobristTable[pos.first][pos.second][aiColor - 1];

            int eval = minimax(sim, depth - 1, alpha, beta, false, aiColor, nextHash);

            if (timeOut) break;

            if (eval > currentBestVal) {
                currentBestVal = eval;
                currentBestMove = pos;
            }
            alpha = std::max(alpha, eval);
        }

        // 【致命 Bug 修复 2】如果超时被打断，废弃残缺数据，保留上一层的完整正确决策！
        if (!timeOut) {
            bestMoveOverall = currentBestMove;
            if (currentBestVal >= SCORE_WIN / 2) break; // 已发现必胜VCF路径，不再浪费时间
        } else {
            break;
        }
    }

    return bestMoveOverall;
}

// ========== 核心 Minimax + Alpha-Beta ==========
int AI::minimax(Game& game, int depth, int alpha, int beta, bool maximizing, int aiColor, uint64_t hash) {
    if (++searchNodeCount % 1024 == 0) {
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - searchStartTime).count() > searchMaxTimeMs) {
            timeOut = true;
            return 0;
        }
    }
    if (timeOut) return 0;

    int ttIndex = hash % TT.size();
    TTEntry& tte = TT[ttIndex];
    if (tte.hash == hash && tte.depth >= depth) {
        if (tte.flag == 0) return tte.value;
        if (tte.flag == 1 && tte.value >= beta) return tte.value;
        if (tte.flag == 2 && tte.value <= alpha) return tte.value;
    }

    State s = game.getState();
    if (s != State::PLAYING) {
        if (s == State::DRAW) return 0;
        int winner = (s == State::BLACK_WIN) ? 1 : 2;
        int depthBonus = depth * 1000; // 越早获胜/越晚输越好
        return (winner == aiColor) ? (INF - 100 + depthBonus) : (-INF + 100 - depthBonus);
    }

    if (depth == 0) {
        int eval = quickEval(game, aiColor);
        tte.hash = hash;
        tte.depth = depth;
        tte.flag = 0;
        tte.value = eval;
        return eval;
    }

    auto candidates = getCandidateMoves(game);
    if (candidates.empty()) return 0;

    int currentColor = game.getCurrentPlayer();
    int oppColor = (currentColor == 1) ? 2 : 1;

    std::vector<std::pair<int, std::pair<int, int>>> scoredMoves;
    std::pair<int, int> ttMove = (tte.hash == hash) ? tte.bestMove : std::make_pair(-1, -1);

    for (auto pos : candidates) {
        int myScore = evaluatePosition(game, pos.first, pos.second, currentColor);

        // --- 修复绝杀盲区：只要我能连五，立刻剪枝返回极值，绝不浪费时间去算对面的防守！ ---
        if (myScore >= SCORE_WIN) {
            return maximizing ? (INF - 100 + depth * 1000) : (-INF + 100 - depth * 1000);
        }

        int oppScore = evaluatePosition(game, pos.first, pos.second, oppColor);

        int score = 0;
        if (oppScore >= SCORE_WIN) score = 50000000;
        else if (myScore >= SCORE_LIVE_4) score = 10000000;
        else if (oppScore >= SCORE_LIVE_4) score = 5000000;
        else if (myScore >= SCORE_DEAD_4) score = 1000000;
        else if (oppScore >= SCORE_DEAD_4) score = 500000;
        else score = myScore * 2 + oppScore;

        if (pos == ttMove) score += 100000000;
        scoredMoves.push_back({score, pos});
    }

    std::sort(scoredMoves.begin(), scoredMoves.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });

    // 放宽剪枝幅度以防漏算复杂的冲四杀
    size_t maxBranches = (depth >= 6) ? 8 : ((depth >= 4) ? 12 : 25);
    std::vector<std::pair<int, std::pair<int, int>>> prunedMoves;
    for (const auto& item : scoredMoves) {
        if (prunedMoves.size() < maxBranches || item.first >= 500000) {
            prunedMoves.push_back(item);
        } else {
            break;
        }
    }

    // 【致命 Bug 修复 3】记录进循环前的真实 alpha 和 beta 原始值，防止置换表标志混乱
    int originalAlpha = alpha;
    int originalBeta = beta;
    std::pair<int, int> bestMove = prunedMoves[0].second;
    int bestVal = maximizing ? -INF : INF;

    for (auto& item : prunedMoves) {
        auto pos = item.second;
        game.makeMove(pos.first, pos.second);
        uint64_t nextHash = hash ^ zobristTable[pos.first][pos.second][currentColor - 1];

        int eval = minimax(game, depth - 1, alpha, beta, !maximizing, aiColor, nextHash);
        game.undoMove(1);

        if (timeOut) return 0;

        if (maximizing) {
            if (eval > bestVal) { bestVal = eval; bestMove = pos; }
            alpha = std::max(alpha, bestVal);
        } else {
            if (eval < bestVal) { bestVal = eval; bestMove = pos; }
            beta = std::min(beta, bestVal);
        }
        if (beta <= alpha) break;
    }

    tte.hash = hash;
    tte.depth = depth;
    // 使用原始的 originalBeta 判定，修正 Min 节点的置换表下界保存错误
    if (bestVal <= originalAlpha) tte.flag = 2;
    else if (bestVal >= originalBeta) tte.flag = 1;
    else tte.flag = 0;
    tte.value = bestVal;
    tte.bestMove = bestMove;

    return bestVal;
}

int AI::quickEval(const Game& game, int aiColor) const {
    int oppColor = (aiColor == 1) ? 2 : 1;
    int myScore = 0, oppScore = 0;
    auto candidates = getCandidateMoves(game);
    for (auto pos : candidates) {
        myScore += evaluatePosition(game, pos.first, pos.second, aiColor);
        oppScore += evaluatePosition(game, pos.first, pos.second, oppColor);
    }
    return (myScore * 1.5) - oppScore;
}

std::vector<std::pair<int, int>> AI::getCandidateMoves(const Game& game) const {
    std::vector<std::pair<int, int>> candidates;
    bool hasStone = false;
    bool visited[15][15] = {};

    for (int r = 0; r < Game::BOARD_SIZE;++r) {
        for (int c = 0; c < Game::BOARD_SIZE; ++c) {
            if (game.getCell(r, c) != 0) {
                hasStone = true;
                for (int dr = -2; dr <= 2; ++dr) {
                    for (int dc = -2; dc <= 2; ++dc) {
                        int nr = r + dr, nc = c + dc;
                        if (nr >= 0 && nr < Game::BOARD_SIZE && nc >= 0 && nc < Game::BOARD_SIZE
                            && game.getCell(nr, nc) == 0 && !visited[nr][nc]) {
                            visited[nr][nc] = true;
                            candidates.push_back({nr, nc});
                        }
                    }
                }
            }
        }
    }
    if (!hasStone) return {{7, 7}};
    return candidates;
}

AI::Scan AI::scanOneWay(const Game& game, int row, int col, int dRow, int dCol, int color, bool gapAllowed) const {
    Scan result;
    int r = row + dRow, c = col + dCol;
    while (r >= 0 && r < Game::BOARD_SIZE && c >= 0 && c < Game::BOARD_SIZE) {
        int cell = game.getCell(r, c);
        if (cell == color) {
            ++result.count; r += dRow; c += dCol;
        } else if (gapAllowed && cell == 0) {
            int nr = r + dRow, nc = c + dCol;
            if (nr >= 0 && nr < Game::BOARD_SIZE && nc >= 0 && nc < Game::BOARD_SIZE && game.getCell(nr, nc) == color) {
                result.hasGap = true;
                // 【致命 Bug 修复 1】: 绝不能在这里 ++result.count！
                // 把坐标前移后，交由下一个 while 循环迭代去识别这颗子，防止跳空识别时"一子两算"！
                r = nr; c = nc; gapAllowed = false;
            } else {
                result.openEnd = true; break;
            }
        } else {
            result.openEnd = (cell == 0); break;
        }
    }
    return result;
}

// ========== 极强算杀阵型评估器 ==========
int AI::evaluatePosition(const Game& game, int row, int col, int color) const {
    const int dirs[4][2] = { {0, 1}, {1, 0}, {1, 1}, {1, -1} };
    int totalScore = 0;

    int live3Count = 0;
    int dead4Count = 0;
    int live2Count = 0;

    for (const auto& d : dirs) {
        Scan fwdC = scanOneWay(game, row, col, d[0], d[1], color, false);
        Scan bwdC = scanOneWay(game, row, col, -d[0], -d[1], color, false);
        int countContig = 1 + fwdC.count + bwdC.count;
        int openEndsC = (fwdC.openEnd ? 1 : 0) + (bwdC.openEnd ? 1 : 0);

        Scan fwdG = scanOneWay(game, row, col, d[0], d[1], color, true);
        Scan bwdGF = scanOneWay(game, row, col, -d[0], -d[1], color, false);
        int countGapFwd = 1 + fwdG.count + bwdGF.count;
        int openEndsGapFwd = (fwdG.openEnd ? 1 : 0) + (bwdGF.openEnd ? 1 : 0);

        Scan fwdGB = scanOneWay(game, row, col, d[0], d[1], color, false);
        Scan bwdG = scanOneWay(game, row, col, -d[0], -d[1], color, true);
        int countGapBwd = 1 + fwdGB.count + bwdG.count;
        int openEndsGapBwd = (fwdGB.openEnd ? 1 : 0) + (bwdG.openEnd ? 1 : 0);

        int bestCount = countContig;
        int bestOpenEnds = openEndsC;
        bool isGapped = false;

        if (fwdG.hasGap && countGapFwd > bestCount) { bestCount = countGapFwd; bestOpenEnds = openEndsGapFwd; isGapped = true; }
        if (bwdG.hasGap && countGapBwd > bestCount) { bestCount = countGapBwd; bestOpenEnds = openEndsGapBwd; isGapped = true; }
        if (countContig >= bestCount && !isGapped) { bestCount = countContig; bestOpenEnds = openEndsC; isGapped = false; }

        if (bestCount >= 5) {
            // 【致命 Bug 修复】gap 扫描可能凑出 ≥5 的数量（例如 X X _ _ X X
            // 跳过空位后计数为 5），但中间有空格不连续，不是真正的五连！
            // 只有纯连续（!isGapped）才是真绝杀。
            if (!isGapped) {
                totalScore += SCORE_WIN;
            } else {
                // 5 子但带空 → 最多算冲四，绝对不给出 SCORE_WIN
                totalScore += SCORE_DEAD_4;
                dead4Count++;
            }
        } else if (bestCount == 4) {
            if (isGapped) {
                totalScore += SCORE_DEAD_4;
                dead4Count++;
            } else {
                if (bestOpenEnds == 2) {
                    totalScore += SCORE_LIVE_4;
                } else if (bestOpenEnds == 1) {
                    totalScore += SCORE_DEAD_4;
                    dead4Count++;
                }
            }
        } else if (bestCount == 3) {
            if (isGapped) {
                if (bestOpenEnds >= 1) totalScore += SCORE_DEAD_3;
            } else {
                if (bestOpenEnds == 2) {
                    totalScore += SCORE_LIVE_3;
                    live3Count++;
                }
                else if (bestOpenEnds == 1) totalScore += SCORE_DEAD_3;
            }
        } else if (bestCount == 2) {
            if (bestOpenEnds == 2) {
                totalScore += SCORE_LIVE_2;
                live2Count++;
            }
            else if (bestOpenEnds == 1) totalScore += SCORE_DEAD_2;
        }
    }

    // --- 核心进攻套路大赏：主动做局识别 ---
    if (dead4Count >= 2 || (dead4Count >= 1 && live3Count >= 1) || live3Count >= 2) {
        totalScore += SCORE_LIVE_4; // 【一子双杀】双冲四、冲四活三、双活三：对面死定了
    } else if (live3Count >= 1 && live2Count >= 1) {
        totalScore += SCORE_LIVE_3 + 2000; // 【活三生二】最佳压制位
    } else if (dead4Count >= 1 && live2Count >= 1) {
        totalScore += SCORE_DEAD_4 + 2000; // 【冲四活二】带着杀意的布局
    } else if (live2Count >= 2) {
        totalScore += SCORE_LIVE_3; // 【双活二】极其容易在下一手转为绝杀
    }

    return totalScore;
}
