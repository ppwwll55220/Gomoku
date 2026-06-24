#include "soundmanager.h"

#ifdef Q_OS_ANDROID
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#endif

SoundManager::SoundManager(QObject *parent)
    : QObject(parent)
    , enabled(true)
{
    moveSound = new QSoundEffect(this);
    winSound = new QSoundEffect(this);
    loseSound = new QSoundEffect(this);

#ifdef Q_OS_ANDROID
    // On Android, QSoundEffect cannot play from qrc resources because
    // the underlying Android SoundPool/MediaPlayer APIs need real file
    // paths. Use assets:// scheme so Qt extracts them automatically,
    // or fall back to copying from qrc to the app's data directory.
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir + "/sounds");

    // QFile::copy returns false if dest already exists; remove old files
    // first to ensure clean copies on every launch.
    QString movePath = dataDir + "/sounds/move.wav";
    QString winPath  = dataDir + "/sounds/win.wav";
    QString losePath = dataDir + "/sounds/lose.wav";

    // Only copy if files don't already exist (first launch)
    if (!QFile::exists(movePath))
        QFile::copy(":/sounds/move.wav", movePath);
    if (!QFile::exists(winPath))
        QFile::copy(":/sounds/win.wav", winPath);
    if (!QFile::exists(losePath))
        QFile::copy(":/sounds/lose.wav", losePath);

    moveSound->setSource(QUrl::fromLocalFile(movePath));
    winSound->setSource(QUrl::fromLocalFile(winPath));
    loseSound->setSource(QUrl::fromLocalFile(losePath));
#else
    moveSound->setSource(QUrl("qrc:/sounds/move.wav"));
    winSound->setSource(QUrl("qrc:/sounds/win.wav"));
    loseSound->setSource(QUrl("qrc:/sounds/lose.wav"));
#endif
}

void SoundManager::playMove() {
    if (enabled && moveSound) moveSound->play();
}

void SoundManager::playWin() {
    if (enabled && winSound) winSound->play();
}

void SoundManager::playLose() {
    if (enabled && loseSound) loseSound->play();
}

void SoundManager::setEnabled(bool e) { enabled = e; }
bool SoundManager::isEnabled() const { return enabled; }
