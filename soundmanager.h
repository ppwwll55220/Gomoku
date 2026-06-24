#ifndef SOUNDMANAGER_H
#define SOUNDMANAGER_H

#include <QObject>
#include <QSoundEffect>

class SoundManager : public QObject {
    Q_OBJECT
public:
    explicit SoundManager(QObject *parent = nullptr);

    void playMove();
    void playWin();
    void playLose();
    void setEnabled(bool enabled);
    bool isEnabled() const;

private:
    QSoundEffect *moveSound;
    QSoundEffect *winSound;
    QSoundEffect *loseSound;
    bool enabled;
};

#endif // SOUNDMANAGER_H
