#pragma once

#include "common/Aliases.hpp"
#include "util/QStringHash.hpp"  // IWYU pragma: keep

#include <pajlada/signals/signal.hpp>
#include <pajlada/signals/signalholder.hpp>

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>

#include <memory>
#include <shared_mutex>
#include <vector>

namespace chatterino {

struct Emote;

class WydiosBadges final : public QObject
{
public:
    void initialize();
    void reload();

    std::vector<std::shared_ptr<const Emote>> getBadges(const UserId &userID);

    pajlada::Signals::NoArgSignal badgesUpdated;

private:
    bool applyPayload(const QByteArray &payload);

    mutable std::shared_mutex mutex_;

    // Twitch user ID -> badges belonging to that user.
    QHash<QString, std::vector<std::shared_ptr<const Emote>>> users_;

    QTimer refreshTimer_;
    pajlada::Signals::SignalHolder signalHolder_;
};

}  // namespace chatterino
