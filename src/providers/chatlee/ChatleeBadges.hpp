#pragma once

#include <pajlada/signals/signal.hpp>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

#include <memory>
#include <shared_mutex>

namespace chatterino {

struct Emote;

/// Chatlee's badges, from the feed it offers Chatterino forks
/// (https://chatlee.lol/developers). Only read: nothing is sent to Chatlee but
/// the request itself.
class ChatleeBadges final : public QObject
{
public:
    static ChatleeBadges &instance();

    void start();
    /// Asks for the list again now, for "Reload badges and paints"
    void reload()
    {
        this->request();
    }

    pajlada::Signals::NoArgSignal badgesUpdated;

    /// The badge this person wears on Chatlee, or nullptr
    std::shared_ptr<const Emote> getBadge(const QString &userId) const;

private:
    void request();
    bool apply(const QByteArray &payload);

    QByteArray lastPayload_;
    mutable std::shared_mutex mutex_;
    QHash<QString, std::shared_ptr<const Emote>> users_;
};

}  // namespace chatterino
