#include "providers/bttv/BttvPersonalEmotes.hpp"

#include "Application.hpp"
#include "common/Channel.hpp"
#include "providers/bttv/BttvEmotes.hpp"
#include "providers/twitch/TwitchIrcServer.hpp"
#include "singletons/Settings.hpp"
#include "util/PostToThread.hpp"

#include <mutex>
#include <utility>

namespace chatterino {

namespace {

constexpr qsizetype MAX_USERS = 5000;

}  // namespace

BttvPersonalEmotes &BttvPersonalEmotes::instance()
{
    static auto *emotes = new BttvPersonalEmotes();
    return *emotes;
}

void BttvPersonalEmotes::setEmotes(const QString &userId,
                                   const QJsonArray &emotes)
{
    if (userId.isEmpty())
    {
        return;
    }
    postToThread([this, userId, emotes] {
        std::shared_ptr<const EmoteMap> map;
        {
            std::unique_lock lock(this->mutex_);
            if (emotes.isEmpty())
            {
                this->users_.remove(userId);
                return;
            }
            const auto known = this->users_.constFind(userId);
            if (known != this->users_.cend() && known->json == emotes)
            {
                return;
            }
            if (this->users_.size() >= MAX_USERS)
            {
                this->users_.clear();
            }
            map = std::make_shared<const EmoteMap>(
                bttv::detail::parsePersonalEmotes(emotes));
            this->users_.insert(userId, {emotes, map});
        }
        if (isAppAboutToQuit() || !getSettings()->enableBTTVPersonalEmotes)
        {
            return;
        }
        getApp()->getTwitch()->forEachChannelAndSpecialChannels(
            [&](const auto &channel) {
                channel->upsertPersonalSeventvEmotes(userId, map, true);
            });
    });
}

std::shared_ptr<const EmoteMap> BttvPersonalEmotes::getEmotes(
    const QString &userId) const
{
    if (!getSettings()->enableBTTVPersonalEmotes)
    {
        return nullptr;
    }
    std::shared_lock lock(this->mutex_);
    const auto found = this->users_.constFind(userId);
    return found == this->users_.cend() ? nullptr : found->emotes;
}

}  // namespace chatterino
