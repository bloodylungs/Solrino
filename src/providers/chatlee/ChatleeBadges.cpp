#include "providers/chatlee/ChatleeBadges.hpp"

#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "common/QLogging.hpp"
#include "messages/Emote.hpp"
#include "messages/Image.hpp"
#include "messages/ImageSet.hpp"
#include "singletons/Settings.hpp"

#include <pajlada/signals/signalholder.hpp>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QUrl>

#include <mutex>

namespace chatterino {

namespace {

constexpr auto FEED_URL =
    "https://api.chatlee.lol/api/chatlee/badges/chatterino";
constexpr qsizetype MAX_BYTES = 8 * 1024 * 1024;
constexpr int FIRST_REQUEST_MS = 4500;
// Chatlee suggests every 5 minutes; this is gentler
constexpr int REFRESH_MS = 10 * 60 * 1000;

}  // namespace

ChatleeBadges &ChatleeBadges::instance()
{
    static auto *badges = new ChatleeBadges();
    return *badges;
}

void ChatleeBadges::start()
{
    QTimer::singleShot(FIRST_REQUEST_MS, this, [this] {
        this->request();
    });
    auto *timer = new QTimer(this);
    timer->setTimerType(Qt::VeryCoarseTimer);
    QObject::connect(timer, &QTimer::timeout, this, [this] {
        this->request();
    });
    timer->start(REFRESH_MS);

    static pajlada::Signals::SignalHolder holder;
    getSettings()->showBadgesChatlee.connect(
        [this](bool on, auto) {
            if (on)
            {
                this->request();
            }
        },
        holder, false);
}

std::shared_ptr<const Emote> ChatleeBadges::getBadge(
    const QString &userId) const
{
    std::shared_lock lock(this->mutex_);
    return this->users_.value(userId);
}

void ChatleeBadges::request()
{
    // Nothing is requested from Chatlee while its badges are turned off
    if (!getSettings()->showBadgesChatlee)
    {
        return;
    }
    NetworkRequest(QString::fromLatin1(FEED_URL))
        .header("Accept", "application/json")
        .timeout(20000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([this](const NetworkResult &result) {
            const auto data = result.getData();
            if (data == this->lastPayload_)
            {
                return;
            }
            if (!this->apply(data))
            {
                qCWarning(chatterinoApp)
                    << "[Chatlee] Ignoring an invalid badge list.";
                return;
            }
            this->lastPayload_ = data;
            this->badgesUpdated.invoke();
        })
        .onError([](const NetworkResult &result) {
            qCWarning(chatterinoApp)
                << "[Chatlee] Badge request failed:" << result.formatError();
        })
        .execute();
}

bool ChatleeBadges::apply(const QByteArray &payload)
{
    const auto root = QJsonDocument::fromJson(payload).object();
    if (!root.value("badges").isArray())
    {
        return false;
    }

    QHash<QString, std::shared_ptr<const Emote>> users;
    for (const auto &value : root.value("badges").toArray())
    {
        const auto json = value.toObject();
        const auto id = json.value("id").toString().trimmed();
        const auto name = json.value("tooltip").toString().trimmed().left(80);
        // Chatlee gives the same sharp picture for every size
        const auto address = json.value("image3").toString();
        const QUrl url(address, QUrl::StrictMode);
        if (id.isEmpty() || id.size() > 128 || name.isEmpty() ||
            address.size() > 2048 || !url.isValid() ||
            url.scheme() != QStringLiteral("https") ||
            !url.host().endsWith(QStringLiteral(".chatlee.lol")))
        {
            continue;
        }
        const auto badge = std::make_shared<const Emote>(Emote{
            .name = EmoteName{QStringLiteral("chatlee:") + id},
            .images = ImageSet{Image::fromAutoscaledUrl(Url{address}, 18)},
            .tooltip = Tooltip{name.toHtmlEscaped()},
            .homePage = Url{QStringLiteral("https://chatlee.lol")},
            .id = EmoteId{QStringLiteral("chatlee:") + id},
        });
        for (const auto &user : json.value("users").toArray())
        {
            const auto userId = user.toString();
            if (!userId.isEmpty() && userId.size() <= 20 &&
                !users.contains(userId))
            {
                users.insert(userId, badge);
            }
        }
    }

    std::unique_lock lock(this->mutex_);
    this->users_ = std::move(users);
    return true;
}

}  // namespace chatterino
