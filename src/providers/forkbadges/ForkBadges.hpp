#pragma once

#include <pajlada/signals/signal.hpp>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

#include <array>
#include <memory>
#include <shared_mutex>
#include <vector>

namespace chatterino {

struct Emote;

/// Badges of other chat apps and bots. Most publish one list of who has which
/// badge. Those are only read: nothing is sent but the request for the list.
/// cyex.tv and EloWard have no list, so they're asked about the people chatting
/// (EloWard only in League of Legends streams). Nothing at all is sent for an
/// app that's off.
class ForkBadges final : public QObject
{
public:
    enum class App {
        Limerino,
        Chatsen,
        /// Chatsen's older list, for people who aren't on the newer one
        ChatsenOld,
        DankChat,
        Chatty,
        Satorino,
        Moddex,
        PolandBot,
        Pears,
        UChat,
        BChat,
        Enhancer,
        SevenOverlay,
        Folhinha,
        Turteg,
        Betterino,
        Twir,
        CyexDeck,
    };
    static constexpr size_t APP_COUNT = 18;

    struct Badge {
        /// The app's place in the badge order, like "li"
        QString key;
        std::shared_ptr<const Emote> emote;
    };

    static ForkBadges &instance();

    void start();
    /// Asks every app again now, for "Reload badges and paints"
    void reload();

    pajlada::Signals::NoArgSignal badgesUpdated;

    /// What this person wears, for the apps whose badges are on. Chatty lists
    /// people by login, the others by user ID.
    std::vector<Badge> getBadges(const QString &userId,
                                 const QString &login) const;

    /// Someone wrote in a League of Legends stream: finds their rank
    void askRank(const QString &login);

    /// The place in the badge order of a badge from here, or an empty string
    static QString keyOf(const Emote &emote);
    /// The app's name for a place in the badge order, or an empty string
    static QString nameOfKey(const QString &key);

private:
    using Wearers = QHash<QString, std::shared_ptr<const Emote>>;

    ForkBadges() = default;

    void request(App app);
    void received(App app, const QByteArray &data);

    std::array<QByteArray, APP_COUNT> lastPayloads_;
    mutable std::shared_mutex mutex_;
    std::array<Wearers, APP_COUNT> wearers_;
};

}  // namespace chatterino
