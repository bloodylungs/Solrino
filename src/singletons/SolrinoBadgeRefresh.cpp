#include "singletons/SolrinoBadgeRefresh.hpp"

#include "Application.hpp"
#include "common/Channel.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "messages/Message.hpp"
#include "messages/MessageBuilder.hpp"
#include "providers/badgehq/BadgeHQBadges.hpp"
#include "providers/bluzyrino/BluzyrinoBadges.hpp"
#include "providers/bttv/BttvBadges.hpp"
#include "providers/ffzap/FfzApBadges.hpp"
#include "providers/chatlee/ChatleeBadges.hpp"
#include "providers/forkbadges/ForkBadges.hpp"
#include "providers/jilchat/JilChatBadges.hpp"
#include "providers/jiltv/JilTV.hpp"
#include "providers/chatterino/ChatterinoBadges.hpp"
#include "providers/ffz/FfzBadges.hpp"
#include "providers/homies/HomiesBadges.hpp"
#include "providers/moltorino/MoltorinoOriginalBadges.hpp"
#include "providers/moltorino/MoltorinoSupporterBadges.hpp"
#include "providers/moltorino/StreamNookBadges.hpp"
#include "providers/seventv/SeventvBadges.hpp"
#include "providers/seventv/SeventvPaints.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "providers/twitch/TwitchChannel.hpp"
#include "providers/twitch/TwitchIrcServer.hpp"
#include "providers/wydios/WydiosBadges.hpp"
#include "util/PostToThread.hpp"
#include "common/network/NetworkRequest.hpp"
#include "common/SolrinoVersion.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"

#include <QJsonObject>

#include <pajlada/signals/signalholder.hpp>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSet>
#include <QTimer>

namespace chatterino {

namespace {

/// Only the newest messages in each chat are redone: older ones are out of
/// sight, and long histories would take too long
constexpr size_t MESSAGES_PER_CHAT = 300;
/// 7TV sends badge changes all the time while people chat, so this runs at
/// most this often
constexpr int SETTLE_MS = 1500;

QTimer *settleTimer = nullptr;

void redoBadges()
{
    auto *app = tryGetApp();
    if (app == nullptr || isAppAboutToQuit())
    {
        return;
    }
    const auto me = app->getAccounts()->twitch.getCurrent()->getUserId();
    app->getTwitch()->forEachChannel([&me](const ChannelPtr &channel) {
        if (channel == nullptr || channel->getType() != Channel::Type::Twitch)
        {
            return;
        }
        const auto messages = channel->getMessageSnapshot(MESSAGES_PER_CHAT);
        const auto total = channel->countMessages();
        const auto first = total >= messages.size() ? total - messages.size()
                                                    : 0;
        for (size_t i = 0; i < messages.size(); ++i)
        {
            const auto &message = messages[i];
            auto fresh = MessageBuilder::withFreshBadges(
                message, !me.isEmpty() && message->userID == me);
            if (fresh != nullptr)
            {
                channel->replaceMessage(first + i, message, fresh);
            }
        }
    });
}

void soon()
{
    postToThread([] {
        if (settleTimer != nullptr && !settleTimer->isActive())
        {
            settleTimer->start();
        }
    });
}

}  // namespace

namespace {

/// Tells Solrino's server whether others may see that you use Solrino
void shareUsingSolrino()
{
    auto *app = tryGetApp();
    if (app == nullptr || isAppAboutToQuit())
    {
        return;
    }
    const auto account = app->getAccounts()->twitch.getCurrent();
    if (account->isAnon())
    {
        return;
    }
    const bool on = getSettings()->solrinoShareUsingSolrino;
    NetworkRequest(QString::fromLatin1(SOLRINO_BADGE_SERVER) +
                       QStringLiteral("/v2/solrino/me"),
                   NetworkRequestType::Put)
        .header("Authorization",
                ("OAuth " + account->getOAuthToken()).toUtf8())
        .json(QJsonObject{{QStringLiteral("userId"), account->getUserId()},
                          {QStringLiteral("on"), on}})
        .timeout(15000)
        .execute();
}

/// The people who talked most recently in every open chat, `chat` first
std::vector<SeventvPaints::Wearer> recentChatters(const ChannelPtr &chat)
{
    constexpr size_t PEOPLE_MAX = 600;
    std::vector<SeventvPaints::Wearer> people;
    QSet<QString> seen;
    const auto add = [&](const ChannelPtr &channel) {
        if (channel == nullptr)
        {
            return;
        }
        const auto messages = channel->getMessageSnapshot(MESSAGES_PER_CHAT);
        for (auto it = messages.rbegin();
             it != messages.rend() && people.size() < PEOPLE_MAX; ++it)
        {
            const auto &message = *it;
            // YouTube and TikTok names aren't 7TV accounts, and a Kick ID
            // means someone else on Twitch
            const bool kick = message->platform == MessagePlatform::Kick;
            if ((!kick && message->platform != MessagePlatform::AnyOrTwitch) ||
                message->userID.isEmpty() || message->loginName.isEmpty())
            {
                continue;
            }
            const auto key = (kick ? u'k' : u't') + message->userID;
            if (!seen.contains(key))
            {
                seen.insert(key);
                people.push_back({message->userID, message->loginName, kick});
            }
        }
    };
    add(chat);
    for (const auto &channel : getApp()->getWindows()->openChats())
    {
        add(channel);
    }
    return people;
}

}  // namespace

void reloadBadgesAndPaints(const ChannelPtr &chat)
{
    assertInGuiThread();
    auto *app = tryGetApp();
    if (app == nullptr || isAppAboutToQuit())
    {
        return;
    }
    // Once is enough: everyone is asked at the same time
    static QElapsedTimer last;
    constexpr qint64 REST_MS = 10000;
    if (last.isValid() && last.elapsed() < REST_MS)
    {
        chat->addSystemMessage(
            QStringLiteral("Badges and paints were just reloaded. Try again "
                           "in a few seconds."));
        return;
    }
    last.start();

    app->getMoltorinoSupporterBadges()->refreshNow();
    app->getChatterinoBadges()->reload();
    app->getFfzBadges()->load();
    app->getFfzApBadges()->reload();
    app->getBluzyrinoBadges()->reload();
    app->getJilChatBadges()->reload();
    app->getWydiosBadges()->reload();
    app->getBadgeHQBadges()->reload();
    if (getSettings()->showBadgesHomiesSupporter ||
        getSettings()->showBadgesHomiesCustom)
    {
        app->getHomiesBadges()->reload();
    }
    app->getSeventvBadges()->reload();
    MoltorinoOriginalBadges::instance().reload();
    StreamNookBadges::instance().reload();
    ChatleeBadges::instance().reload();
    ForkBadges::instance().reload();
    JilTV::instance().reload();

    const auto people = recentChatters(chat);
    chat->addSystemMessage(
        QStringLiteral("Reloading every badge and paint, for %1 %2 in your "
                       "open chats...")
            .arg(people.size())
            .arg(people.size() == 1 ? u"person" : u"people"));

    const std::weak_ptr<Channel> weak = chat;
    app->getSeventvPaints()->reload(people, [weak](int changed, bool answered) {
        // The lists arrive in a few seconds. Services that are asked about
        // one person at a time take a little longer, so it's done twice.
        redoBadges();
        QTimer::singleShot(4000, settleTimer, [weak, changed, answered] {
            redoBadges();
            if (auto *app = tryGetApp())
            {
                app->getWindows()->forceLayoutChannelViews();
            }
            if (const auto chat = weak.lock())
            {
                chat->addSystemMessage(
                    !answered
                        ? QStringLiteral(
                              "Badges reloaded, but 7TV didn't answer, so its "
                              "paints and badges may be old.")
                    : changed == 0
                        ? QStringLiteral("Badges and paints reloaded.")
                        : QStringLiteral("Badges and paints reloaded. %1 %2 a "
                                         "new 7TV paint or badge.")
                              .arg(changed)
                              .arg(changed == 1 ? u"person has"
                                                : u"people have"));
            }
        });
        QTimer::singleShot(15000, settleTimer, [] {
            redoBadges();
        });
    });
}

void startSolrinoBadgeRefresh()
{
    if (settleTimer != nullptr)
    {
        return;
    }
    settleTimer = new QTimer(QCoreApplication::instance());
    settleTimer->setSingleShot(true);
    settleTimer->setInterval(SETTLE_MS);
    QObject::connect(settleTimer, &QTimer::timeout, settleTimer, [] {
        redoBadges();
    });

    static pajlada::Signals::SignalHolder holder;
    auto *app = getApp();

    holder.managedConnect(app->getAccounts()->twitch.currentUserChanged, [] {
        shareUsingSolrino();
    });
    getSettings()->solrinoShareUsingSolrino.connect(
        [](const bool &, auto) {
            shareUsingSolrino();
        },
        holder);
    // Your own and others' icons appear or go once the list changes
    getSettings()->solrinoShowSolrinoUsers.connect(
        [](const bool &, auto) {
            soon();
        },
        holder, false);
    const auto watch = [](pajlada::Signals::NoArgSignal &signal) {
        holder.managedConnect(signal, [] {
            soon();
        });
    };
    if (auto *p = app->getMoltorinoSupporterBadges())
    {
        watch(p->badgesUpdated);
    }
    if (auto *p = app->getBluzyrinoBadges())
    {
        watch(p->badgesUpdated);
    }
    if (auto *p = app->getJilChatBadges())
    {
        watch(p->badgesUpdated);
    }
    watch(JilTV::instance().badgesUpdated);
    watch(ChatleeBadges::instance().badgesUpdated);
    watch(ForkBadges::instance().badgesUpdated);
    if (auto *p = app->getWydiosBadges())
    {
        watch(p->badgesUpdated);
    }
    if (auto *p = app->getBadgeHQBadges())
    {
        watch(p->badgesUpdated);
    }
    if (auto *p = app->getFfzApBadges())
    {
        watch(p->badgesUpdated);
    }
    if (auto *p = app->getSeventvBadges())
    {
        watch(p->badgesChanged);
    }
    if (auto *p = app->getBttvBadges())
    {
        watch(p->badgesChanged);
    }
}

}  // namespace chatterino
