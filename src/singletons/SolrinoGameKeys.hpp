#pragma once

#include <pajlada/signals/signal.hpp>
#include <pajlada/signals/signalholder.hpp>
#include <QAbstractNativeEventFilter>
#include <QKeySequence>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <vector>

class QShortcut;

namespace chatterino {

/// Keys that switch your own stream to a game with one press.
///
/// To stay out of the way of typing and playing, a key has to be F13 to F24,
/// or any other key together with two of Ctrl, Alt and Shift. They only work
/// while Solrino is in front, unless "Work everywhere" is on.
class SolrinoGameKeys final : public QObject, public QAbstractNativeEventFilter
{
public:
    struct Game {
        QString id;
        QString name;
        /// Empty until one is chosen
        QKeySequence key;
    };

    static SolrinoGameKeys &instance();

    void start();

    const std::vector<Game> &games() const;
    /// Adds a game without a key. Does nothing if it's there already.
    void add(const QString &id, const QString &name);
    void remove(const QString &id);
    /// Sets a game's key, or removes it with an empty one. Returns why the key
    /// can't be used, or an empty string if it's set.
    QString setKey(const QString &id, const QKeySequence &key);

    /// Switches your stream to the game now
    void switchTo(const QString &id);

    /// Turns the keys off while a new one is being pressed in settings
    void setPaused(bool paused);

    /// Whether Windows let us have the key. Another app may be using it.
    bool isTaken(const QString &id) const;

    /// Games or keys were added, changed or removed
    pajlada::Signals::NoArgSignal changed;
    /// How the last switch went, to show in settings
    pajlada::Signals::Signal<const QString &> switched;

    bool nativeEventFilter(const QByteArray &eventType, void *message,
                           qintptr *result) override;

private:
    SolrinoGameKeys() = default;

    void load();
    void save();
    void applyKeys();
    void releaseKeys();
    /// Why this key would get in the way, or an empty string if it won't
    QString problemWith(const QKeySequence &key, const QString &gameId) const;
    void report(const QString &text);

    std::vector<Game> games_;
    std::vector<QPointer<QShortcut>> shortcuts_;
    /// Games whose key is registered with Windows, by the number it knows
    /// them by
    QStringList registered_;
    QStringList taken_;
    bool paused_ = false;
    /// Goes up with each press, so only the newest one counts
    int press_ = 0;
    pajlada::Signals::SignalHolder connections_;
};

}  // namespace chatterino
