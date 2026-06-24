#ifndef STATS_H
#define STATS_H

#include <QSettings>

class Stats {
public:
    Stats();

    void recordWin();
    void recordLoss();
    void recordDraw();
    void reset();

    int getWins() const;
    int getLosses() const;
    int getDraws() const;
    int getTotalGames() const;

    void load();
    void save();

private:
    int wins;
    int losses;
    int draws;
    QSettings settings;
};

#endif // STATS_H
