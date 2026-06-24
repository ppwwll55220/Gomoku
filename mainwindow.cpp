#include "mainwindow.h"
#include "boardwidget.h"

#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <QMessageBox>
#include <QTimer>
#include <QPushButton>
#include <QSizePolicy>
#include <QtConcurrent/QtConcurrent>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , aiWatcher(nullptr)
    , aiDelayTimer(nullptr)
{
    soundManager = new SoundManager(this);

    // One-shot timer: 150ms delay so the board visually updates before AI starts thinking.
    // Stored as a member so undo can cancel it.
    aiDelayTimer = new QTimer(this);
    aiDelayTimer->setSingleShot(true);
    connect(aiDelayTimer, &QTimer::timeout, this, &MainWindow::aiMove);

    // Central widget — board
    boardWidget = new BoardWidget(this);
    boardWidget->setGame(&game);
    setCentralWidget(boardWidget);

    connect(boardWidget, &BoardWidget::cellClicked,
            this, &MainWindow::onCellClicked);

#ifdef Q_OS_ANDROID
    setupAndroidUI();

    // Force native window for proper Android surface rendering
    boardWidget->setAttribute(Qt::WA_NativeWindow, true);
    boardWidget->update();

    // showMaximized avoids notch punch-hole occlusion; cleaner than showFullScreen
    showMaximized();
#else
    setupDesktopUI();
    setMinimumSize(500, 550);
    resize(600, 670);
#endif

    setWindowTitle("五子棋");
    updateStatusBar();
}

MainWindow::~MainWindow() {}

// ========== DESKTOP UI ==========

#ifndef Q_OS_ANDROID
void MainWindow::setupDesktopUI() {
    // ── Game menu ──
    QMenu *gameMenu = menuBar()->addMenu("游戏(&G)");
    gameMenu->addAction("新游戏(&N)", this, &MainWindow::onNewGame);
    gameMenu->addAction("悔棋(&U)", QKeySequence("Ctrl+Z"), this, &MainWindow::onUndo);
    gameMenu->addSeparator();
    gameMenu->addAction("退出(&Q)", this, &QWidget::close);

    // ── Mode menu ──
    QMenu *modeMenu = menuBar()->addMenu("模式(&M)");

    QAction *pvpAction = modeMenu->addAction("人人对战", this, &MainWindow::onModePVP);
    pvpAction->setCheckable(true);
    pvpAction->setChecked(true);

    QAction *pvcRandomAction = modeMenu->addAction("人机(简单)", this, &MainWindow::onModePVCRandom);
    pvcRandomAction->setCheckable(true);

    QAction *pvcSmartAction = modeMenu->addAction("人机(中等)", this, &MainWindow::onModePVCSmart);
    pvcSmartAction->setCheckable(true);

    QAction *pvcHardAction = modeMenu->addAction("人机(困难)", this, &MainWindow::onModePVCHard);
    pvcHardAction->setCheckable(true);

    QActionGroup *modeGroup = new QActionGroup(this);
    modeGroup->addAction(pvpAction);
    modeGroup->addAction(pvcRandomAction);
    modeGroup->addAction(pvcSmartAction);
    modeGroup->addAction(pvcHardAction);

    // ── Options menu ──
    QMenu *optionsMenu = menuBar()->addMenu("选项(&O)");
    soundAction = optionsMenu->addAction("关闭音效", this, &MainWindow::onToggleSound);
    optionsMenu->addAction("重置统计", this, &MainWindow::onResetStats);

    // ── Help menu ──
    QMenu *helpMenu = menuBar()->addMenu("帮助(&H)");
    helpMenu->addAction("关于", this, [this]() {
        QMessageBox::about(this, "关于五子棋",
                           "一个用C++和Qt6开发的五子棋游戏。\n\n"
                           "15×15棋盘，支持人人对战和人机对战。\n"
                           "人机模式提供简单(随机)、中等(启发式)和困难(Minimax)三种难度。");
    });

    // ── Status bar ──
    statusLabel = new QLabel("就绪");
    turnLabel   = new QLabel("当前: 黑棋");
    statsLabel  = new QLabel();

    statusBar()->addWidget(statusLabel);
    statusBar()->addPermanentWidget(turnLabel);
    statusBar()->addPermanentWidget(statsLabel);
}
#endif // !Q_OS_ANDROID

// ========== ANDROID UI ==========

#ifdef Q_OS_ANDROID

// Shared style constants — font-size ≥ 16pt, padding ≥ 10px per requirement
static const char *kToolbarStyle = R"(
    QToolBar {
        background-color: #DCB478;
        border: none;
        spacing: 4px;
        padding: 4px 2px;
    }
)";

static const char *kBarButtonStyle = R"(
    QToolButton, QPushButton {
        font-size: 16pt;
        padding: 10px 4px;
        background-color: #EED9B8;
        border: 1px solid #B8956A;
        border-radius: 8px;
        color: #333;
    }
    QToolButton:pressed, QPushButton:pressed {
        background-color: #D4B896;
    }
)";

static const char *kLabelStyle = R"(
    QLabel {
        font-size: 16pt;
        padding: 6px 2px;
        color: #333;
    }
)";

static const char *kMenuStyle = R"(
    QMenu {
        font-size: 16pt;
        padding: 6px;
    }
    QMenu::item {
        padding: 12px 24px;
    }
)";

void MainWindow::setupAndroidUI() {
    // ═══════════════════════════════════════════════════
    //  TOP BAR — status info only (requirement 1)
    // ═══════════════════════════════════════════════════
    topBar = new QToolBar("状态", this);
    topBar->setObjectName("topBar");
    topBar->setMovable(false);
    topBar->setFloatable(false);
    topBar->setStyleSheet(kToolbarStyle);

    androidStatusLabel = new QLabel("  就绪  ");
    androidTurnLabel   = new QLabel("  当前: 黑棋  ");
    androidStatsLabel  = new QLabel();
    androidStatusLabel->setStyleSheet(kLabelStyle);
    androidTurnLabel->setStyleSheet(kLabelStyle);
    androidStatsLabel->setStyleSheet(kLabelStyle);

    // Let the three labels share the top bar width evenly
    androidStatusLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    androidTurnLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    androidStatsLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    topBar->addWidget(androidStatusLabel);
    topBar->addSeparator();
    topBar->addWidget(androidTurnLabel);
    topBar->addSeparator();
    topBar->addWidget(androidStatsLabel);

    // Explicit Qt::TopToolBarArea — prevents both bars piling on top
    addToolBar(Qt::TopToolBarArea, topBar);

    // ═══════════════════════════════════════════════════
    //  BOTTOM BAR — all actions (requirement 2)
    // ═══════════════════════════════════════════════════
    bottomBar = new QToolBar("操作", this);
    bottomBar->setObjectName("bottomBar");
    bottomBar->setMovable(false);
    bottomBar->setFloatable(false);
    bottomBar->setStyleSheet(kToolbarStyle);

    // --- "新游戏" button ---
    QPushButton *newBtn = new QPushButton("新游戏", this);
    newBtn->setStyleSheet(kBarButtonStyle);
    newBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    connect(newBtn, &QPushButton::clicked, this, &MainWindow::onNewGame);
    bottomBar->addWidget(newBtn);

    // --- "悔棋" button ---
    QPushButton *undoBtn = new QPushButton("悔棋", this);
    undoBtn->setStyleSheet(kBarButtonStyle);
    undoBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    connect(undoBtn, &QPushButton::clicked, this, &MainWindow::onUndo);
    bottomBar->addWidget(undoBtn);

    // --- "模式" dropdown ---
    QToolButton *modeBtn = new QToolButton(this);
    modeBtn->setText("模式");
    modeBtn->setPopupMode(QToolButton::InstantPopup);
    modeBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    modeBtn->setStyleSheet(kBarButtonStyle);
    modeBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    QMenu *modeMenu = new QMenu(modeBtn);
    modeMenu->setStyleSheet(kMenuStyle);

    QAction *pvpAction = modeMenu->addAction("人人对战");
    pvpAction->setCheckable(true);
    pvpAction->setChecked(true);
    connect(pvpAction, &QAction::triggered, this, &MainWindow::onModePVP);

    QAction *pvcRandomAction = modeMenu->addAction("人机(简单)");
    pvcRandomAction->setCheckable(true);
    connect(pvcRandomAction, &QAction::triggered, this, &MainWindow::onModePVCRandom);

    QAction *pvcSmartAction = modeMenu->addAction("人机(中等)");
    pvcSmartAction->setCheckable(true);
    connect(pvcSmartAction, &QAction::triggered, this, &MainWindow::onModePVCSmart);

    QAction *pvcHardAction = modeMenu->addAction("人机(困难)");
    pvcHardAction->setCheckable(true);
    connect(pvcHardAction, &QAction::triggered, this, &MainWindow::onModePVCHard);

    QActionGroup *modeGroup = new QActionGroup(this);
    modeGroup->addAction(pvpAction);
    modeGroup->addAction(pvcRandomAction);
    modeGroup->addAction(pvcSmartAction);
    modeGroup->addAction(pvcHardAction);

    modeBtn->setMenu(modeMenu);
    bottomBar->addWidget(modeBtn);

    // --- "音效" toggle (keep as QAction for onToggleSound compatibility) ---
    soundAction = bottomBar->addAction("关闭音效");
    soundAction->setCheckable(true);
    soundAction->setChecked(true);
    connect(soundAction, &QAction::triggered, this, &MainWindow::onToggleSound);

    // Style the QToolButton that the QAction created
    QToolButton *soundBtn = qobject_cast<QToolButton *>(bottomBar->widgetForAction(soundAction));
    if (soundBtn) {
        soundBtn->setStyleSheet(kBarButtonStyle);
        soundBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        soundBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    }

    // --- "重置" button ---
    QPushButton *resetBtn = new QPushButton("重置", this);
    resetBtn->setStyleSheet(kBarButtonStyle);
    resetBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    connect(resetBtn, &QPushButton::clicked, this, &MainWindow::onResetStats);
    bottomBar->addWidget(resetBtn);

    // Explicit Qt::BottomToolBarArea — prevents overflow into top area
    addToolBar(Qt::BottomToolBarArea, bottomBar);

    // ═══════════════════════════════════════════════════
    //  Alias for shared updateStatusBar() code path
    // ═══════════════════════════════════════════════════
    statusLabel = androidStatusLabel;
    statsLabel  = androidStatsLabel;
    turnLabel   = androidTurnLabel;
}
#endif // Q_OS_ANDROID

// ========== STATUS BAR UPDATE ==========

void MainWindow::updateStatusBar() {
    QString statsText = QString("胜: %1  负: %2  平: %3")
        .arg(stats.getWins())
        .arg(stats.getLosses())
        .arg(stats.getDraws());
    statsLabel->setText(statsText);

    switch (game.getState()) {
    case State::PLAYING:
        turnLabel->setText(game.getCurrentPlayer() == 1
                           ? "当前: 黑棋" : "当前: 白棋");
        break;
    case State::BLACK_WIN:
        turnLabel->setText("黑棋获胜!");
        break;
    case State::WHITE_WIN:
        turnLabel->setText("白棋获胜!");
        break;
    case State::DRAW:
        turnLabel->setText("平局!");
        break;
    }
}

// ========== GAME PLAY ==========

void MainWindow::onCellClicked(int row, int col) {
    if (game.getState() != State::PLAYING) return;

    // Don't allow clicks while AI is thinking
    if (aiWatcher && aiWatcher->isRunning()) return;

    // In PVC mode, only allow human (player 1 = black) to move
    if (game.getMode() != Mode::PVP && game.getCurrentPlayer() != 1) return;

    if (!game.makeMove(row, col)) return;

    soundManager->playMove();
    boardWidget->update();
    updateStatusBar();

    if (game.getState() != State::PLAYING) {
        handleGameOver();
        return;
    }

    // AI move (if in PVC mode and it's white's turn)
    if (game.getMode() != Mode::PVP && game.getCurrentPlayer() == 2) {
        aiDelayTimer->start(150);
    }
}

// ========== ASYNC AI ==========

void MainWindow::aiMove() {
    boardWidget->setEnabled(false);  // prevent user input during AI thinking
    statusLabel->setText("AI 思考中...");

    // Clean up previous watcher if any
    if (aiWatcher) {
        aiWatcher->deleteLater();
    }

    aiWatcher = new QFutureWatcher<std::pair<int,int>>(this);
    connect(aiWatcher, &QFutureWatcher<std::pair<int,int>>::finished,
            this, [this]() {
        auto [row, col] = aiWatcher->result();
        if (row >= 0 && col >= 0) {
            game.makeMove(row, col);
            soundManager->playMove();
            boardWidget->update();
            updateStatusBar();

            if (game.getState() != State::PLAYING) {
                handleGameOver();
            }
        }
        boardWidget->setEnabled(true);
        updateStatusBar();
        aiWatcher->deleteLater();
        aiWatcher = nullptr;
    });

    // Run AI on thread pool
    QFuture<std::pair<int,int>> future = QtConcurrent::run([this]() {
        return ai.getMove(game, game.getMode());
    });
    aiWatcher->setFuture(future);
}

// ========== ACTIONS ==========

void MainWindow::onNewGame() {
    game.reset();
    boardWidget->update();
    updateStatusBar();
    statusLabel->setText("新游戏开始");
}

void MainWindow::onUndo() {
    if (game.getHistory().empty()) return;

    // Cancel any pending AI delay timer — prevents AI from stealing the
    // human's turn after the board has already been reset.
    if (aiDelayTimer) aiDelayTimer->stop();

    // Cancel any in-flight AI computation so the callback doesn't make a
    // stale move on the post-undo board.
    if (aiWatcher && aiWatcher->isRunning()) {
        aiWatcher->cancel();
        aiWatcher->deleteLater();
        aiWatcher = nullptr;
        boardWidget->setEnabled(true);
    }

    if (game.getMode() == Mode::PVP) {
        game.undoMove(1);
    } else {
        // PVC: undo both player and AI move
        game.undoMove(2);
    }

    boardWidget->update();
    updateStatusBar();
    statusLabel->setText("已悔棋");
}

void MainWindow::onModePVP() {
    game.setMode(Mode::PVP);
    onNewGame();
    statusLabel->setText("模式: 人人对战");
}

void MainWindow::onModePVCRandom() {
    game.setMode(Mode::PVC_RANDOM);
    onNewGame();
    statusLabel->setText("模式: 人机(简单)");
}

void MainWindow::onModePVCSmart() {
    game.setMode(Mode::PVC_SMART);
    onNewGame();
    statusLabel->setText("模式: 人机(中等)");
}

void MainWindow::onModePVCHard() {
    game.setMode(Mode::PVC_HARD);
    onNewGame();
    statusLabel->setText("模式: 人机(困难 - Minimax)");
}

void MainWindow::onResetStats() {
    stats.reset();
    updateStatusBar();
    statusLabel->setText("统计已重置");
}

void MainWindow::onToggleSound() {
    soundManager->setEnabled(!soundManager->isEnabled());
    soundAction->setText(soundManager->isEnabled() ? "关闭音效" : "开启音效");
    statusLabel->setText(soundManager->isEnabled() ? "音效: 开" : "音效: 关");
}

// ========== GAME OVER ==========

void MainWindow::handleGameOver() {
    State s = game.getState();

    if (game.getMode() == Mode::PVP) {
        if (s == State::BLACK_WIN) {
            stats.recordWin();
            statusLabel->setText("黑棋获胜!");
            soundManager->playWin();
        } else if (s == State::WHITE_WIN) {
            stats.recordLoss();
            statusLabel->setText("白棋获胜!");
            soundManager->playLose();
        } else {
            stats.recordDraw();
            statusLabel->setText("平局!");
        }
    } else {
        // Human is always black in PVC mode
        if (s == State::BLACK_WIN) {
            stats.recordWin();
            statusLabel->setText("你赢了!");
            soundManager->playWin();
        } else if (s == State::WHITE_WIN) {
            stats.recordLoss();
            statusLabel->setText("AI赢了!");
            soundManager->playLose();
        } else {
            stats.recordDraw();
            statusLabel->setText("平局!");
        }
    }

    updateStatusBar();
}
