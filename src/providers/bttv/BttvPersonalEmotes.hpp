#pragma once

#include "messages/Emote.hpp"

#include <QHash>
#include <QJsonArray>
#include <QString>

#include <memory>
#include <shared_mutex>

namespace chatterino {

/// The emotes BetterTTV Pro users can use in every channel. BetterTTV sends
/// them over its live updates when such a user is active in an open channel.
class BttvPersonalEmotes final
{
public:
    static BttvPersonalEmotes &instance();

    /// Any thread. Shows them in the message the user just sent, too.
    void setEmotes(const QString &userId, const QJsonArray &emotes);

    /// This user's emotes, or nullptr
    std::shared_ptr<const EmoteMap> getEmotes(const QString &userId) const;

private:
    BttvPersonalEmotes() = default;

    struct Entry {
        QJsonArray json;
        std::shared_ptr<const EmoteMap> emotes;
    };

    mutable std::shared_mutex mutex_;
    QHash<QString, Entry> users_;
};

}  // namespace chatterino
