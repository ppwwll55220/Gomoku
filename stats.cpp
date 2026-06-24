#include "stats.h"

Stats::Stats()
    : wins(0)
    , losses(0)
    , draws(0)
    , settings("GomokuApp", "Gomoku")
{
    load();
}

void Stats::load() {
    wins   = settings.value("stats/wins",   0).toInt();
    losses = settings.value("stats/losses", 0).toInt();
    draws  = settings.value("stats/draws",  0).toInt();
}

void Stats::save() {
    settings.setValue("stats/wins",   wins);
    settings.setValue("stats/losses", losses);
    settings.setValue("stats/draws",  draws);
    settings.sync();  // force write — important on Android where app may be killed
}

void Stats::recordWin()  { ++wins;   save(); }
void Stats::recordLoss() { ++losses; save(); }
void Stats::recordDraw() { ++draws;  save(); }

void Stats::reset() {
    wins = losses = draws = 0;
    save();
}

int Stats::getWins() const      { return wins; }
int Stats::getLosses() const    { return losses; }
int Stats::getDraws() const     { return draws; }
int Stats::getTotalGames() const { return wins + losses + draws; }
