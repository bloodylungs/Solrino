#pragma once

#include <pajlada/signals/signal.hpp>
#include <pajlada/signals/signalholder.hpp>
#include <QAbstractNativeEventFilter>
#include <QKeySequence>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <memory>
#include <vector>

class QShortcut;

namespace chatterino {

class TwitchChannel;

/// Keys that switch a stream to a game with one press: your own, or the one
/// whose chat you're in if you're a mod there.
///
/// Any key works. F13 to F24 and keys with two of Ctrl, Alt and Shift are
/// Solrino's alone while it's open. Simpler ones, like ";" or "1", are only
/// watched: they still type and still reach the game. In Solrino itself they
/// count unless something is being typed; the empty chat box, which nearly
/// always has the cursor, doesn't stop them. All only work while Solrino is in front, unless "Work
/// everywhere" is on.
class SolrinoGameKeys final : public QObject, public QAbstractNativeEventFilter
{
public:
    struct Game {
        QString id;
        QString name;
        /// Empty until one is chosen
        QKeySequence key;
        /// The number Windows knows the key by, or 0
        int native = 0;
    };

    static SolrinoGameKeys &instance();

    void start();

    const std::vector<Game> &games() const;
    /// Adds a game without a key. Does nothing if it's there already.
    void add(const QString &id, const QString &name);
    void remove(const QString &id);
    /// Sets a game's key, or removes it with an empty one. Returns why the key
    /// can't be used, or an empty string if it's set.
    QString setKey(const QString &id, const QKeySequence &key, int native);
    /// Something good to know about a key that was just set, or an empty string
    QString adviceFor(const QKeySequence &key) const;
    static QString nameOf(const QKeySequence &key);

    /// Switches your own stream to the game now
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
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    SolrinoGameKeys() = default;

    void load();
    void save();
    void applyKeys();
    void releaseKeys();
    /// Why this key can't be used, or an empty string if it can
    QString problemWith(const QKeySequence &key, const QString &gameId) const;
    void checkWatched();
    /// A game's key was pressed
    void pressed(const QString &id);
    /// Switches the game in someone else's chat
    void switchIn(const std::shared_ptr<TwitchChannel> &channel,
                  const Game &game);
    void report(const QString &text);

    std::vector<Game> games_;
    std::vector<QPointer<QShortcut>> shortcuts_;
    /// Games whose key is registered with Windows, by the number it knows
    /// them by
    QStringList registered_;
    QStringList taken_;
    struct Watched {
        QString gameId;
        int native = 0;
        Qt::KeyboardModifiers modifiers;
        bool down = true;
    };
    std::vector<Watched> watched_;
    /// The watched key being held down in Solrino, or 0
    int heldHere_ = 0;
    QTimer watchTimer_;
    bool paused_ = false;
    /// Goes up with each press, so only the newest one counts
    int press_ = 0;
    pajlada::Signals::SignalHolder connections_;
};

}  // namespace chatterino
