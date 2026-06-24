#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QFutureWatcher>
#include <utility>
#include "game.h"
#include "ai.h"
#include "stats.h"
#include "soundmanager.h"

class BoardWidget;
class QAction;
class QToolBar;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onCellClicked(int row, int col);
    void onNewGame();
    void onUndo();
    void onModePVP();
    void onModePVCRandom();
    void onModePVCSmart();
    void onModePVCHard();
    void onResetStats();
    void onToggleSound();

private:
    void updateStatusBar();
    void aiMove();
    void handleGameOver();

#ifdef Q_OS_ANDROID
    void setupAndroidUI();
    QToolBar *topBar;
    QToolBar *bottomBar;
    QLabel *androidStatusLabel;
    QLabel *androidTurnLabel;
    QLabel *androidStatsLabel;
#else
    void setupDesktopUI();
#endif

    Game game;
    AI ai;
    Stats stats;
    SoundManager *soundManager;
    BoardWidget *boardWidget;
    QLabel *statusLabel;
    QLabel *statsLabel;
    QLabel *turnLabel;
    QAction *soundAction;

    // Async AI
    QFutureWatcher<std::pair<int,int>> *aiWatcher;
    QTimer *aiDelayTimer;  // 150ms delay before AI thinks — allows cancellation on undo
};

#endif // MAINWINDOW_H
