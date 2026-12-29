#pragma once

#include "common/Aliases.hpp"
#include "common/Atomic.hpp"
#include "messages/Emote.hpp"

#include <pajlada/signals/signal.hpp>
#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <shared_mutex>

namespace chatterino {

class Paint;

/// JilTV (jiltv.app): channel emotes, and the badges and name paints chatters
/// wear. Uses the public API it offers chat clients, https://jiltv.app/docs.
///
/// What someone wears can differ per channel, so it's looked up by Twitch
/// login for the channel they chat in, many people per request.
class JilTV final : public QObject
{
public:
    static constexpr auto PAINT_PREFIX = "jiltv:";

    static JilTV &instance();

    void start();
    /// The list of cosmetics, and what everyone wears, are asked for again
    void reload();

    /// Someone's badge arrived or changed
    pajlada::Signals::NoArgSignal badgesUpdated;

    /// The badge this person wears in this channel, or nullptr. Looks them up
    /// if that hasn't happened yet; `badgesUpdated` tells when it has.
    EmotePtr getBadge(const QString &channelLogin, const QString &login);

    /// The paint this person wears, or nullptr
    std::shared_ptr<Paint> getPaint(const QString &login) const;

    /// Looks up what someone wears, unless that's known already
    void lookUp(const QString &channelLogin, const QString &login);

    /// The emotes this person can use everywhere, or nullptr. Known once
    /// they've been looked up, see `lookUp`.
    std::shared_ptr<const EmoteMap> personalEmotes(
        const QString &channelLogin, const QString &login) const;

    /// Emotes every channel has
    std::shared_ptr<const EmoteMap> globalEmotes() const;
    std::optional<EmotePtr> globalEmote(const EmoteName &name) const;

    /// A channel's emotes. Channels that don't use JilTV get an empty map;
    /// when the request fails, `callback` isn't called.
    void loadChannelEmotes(
        const QString &channelId,
        std::function<void(std::shared_ptr<const EmoteMap>)> callback);

private:
    struct Look {
        QString badge;
        QString paint;
        QDateTime expires;
    };

    JilTV() = default;

    void requestCatalog();
    void requestGlobalEmotes();
    bool applyCatalog(const QByteArray &payload);
    void sendLookups();
    void requestLooks(const QString &channel, const QStringList &logins);
    void requestPersonalEmotes(const QString &channel,
                               const QStringList &logins);
    void lookupFailed(const QString &channel, const QStringList &logins);
    void storeLooks(const QString &channel, const QStringList &logins,
                    const QJsonObject &users);

    QTimer lookupTimer_;
    int lookupsInFlight_ = 0;
    QDateTime lookupsPausedUntil_;

    mutable std::shared_mutex mutex_;
    std::atomic<bool> anyPaintWorn_{false};
    std::atomic<bool> catalogLoaded_{false};
    QHash<QString, EmotePtr> badges_;
    QHash<QString, std::shared_ptr<Paint>> paints_;
    /// "channel/login" to what they wear there
    QHash<QString, Look> looks_;
    /// "channel/login" to their personal emotes, for those who have any
    QHash<QString, std::shared_ptr<const EmoteMap>> personal_;
    /// Login to the paint they wore when last looked up
    QHash<QString, QString> paintByLogin_;
    /// Who to look up next, per channel, and the order of the channels
    QHash<QString, QStringList> waiting_;
    QStringList waitingChannels_;
    QSet<QString> asked_;

    Atomic<std::shared_ptr<const EmoteMap>> global_{
        std::make_shared<const EmoteMap>()};
};

}  // namespace chatterino
