#include "providers/wydios/WydiosBadges.hpp"

#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "common/QLogging.hpp"
#include "messages/Emote.hpp"
#include "messages/Image.hpp"
#include "messages/ImageSet.hpp"
#include "singletons/Settings.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

#include <mutex>
#include <shared_mutex>

namespace chatterino {
namespace {

/// Every badge, with the Twitch users who have it on
constexpr auto BADGES_URL = "https://api.wydios.de/badges?platform=twitch";
constexpr qsizetype MAX_PAYLOAD_SIZE = 1024 * 1024;
constexpr int REFRESH_INTERVAL = 30 * 60 * 1000;

bool validUserId(const QString &id)
{
    if (id.isEmpty() || id.size() > 20)
    {
        return false;
    }

    for (const QChar c : id)
    {
        if (c < QLatin1Char('0') || c > QLatin1Char('9'))
        {
            return false;
        }
    }

    return true;
}

bool validImageUrl(const QString &value)
{
    const QUrl url(value, QUrl::StrictMode);

    return value.size() <= 2048 && url.isValid() &&
           url.scheme() == QStringLiteral("https") &&
           url.host().compare(
               QStringLiteral("cdn.wydios.de"),
               Qt::CaseInsensitive) == 0 &&
           url.userInfo().isEmpty() && url.port(-1) == -1 &&
           !url.hasFragment();
}

std::shared_ptr<const Emote> makeBadge(const QJsonObject &object)
{
    const auto id = object.value("id").toVariant().toString();
    const auto slug = object.value("slug").toString();
    const auto name = object.value("name").toString();
    const auto description = object.value("description").toString();
    const auto urls = object.value("urls").toObject();

    const auto imageUrl18 = urls.value("18").toString();
    const auto imageUrl36 = urls.value("36").toString();
    const auto imageUrl72 = urls.value("72").toString();

    if (id.isEmpty() || id.size() > 64 ||
        slug.isEmpty() || slug.size() > 64 ||
        name.isEmpty() || name.size() > 256 ||
        description.size() > 1024 ||
        !validImageUrl(imageUrl18) ||
        !validImageUrl(imageUrl36) ||
        !validImageUrl(imageUrl72))
    {
        return nullptr;
    }

    return std::make_shared<const Emote>(Emote{
        .name = EmoteName{QStringLiteral("wydios:") + slug},
        // Sized by the picture that arrives: the ones Wydios serves aren't
        // always as big as their names say, and then the badge was too large
        .images = ImageSet{Image::fromAutoscaledUrl(Url{imageUrl72}, 18)},
        .tooltip = Tooltip{description.toHtmlEscaped()},
        .homePage = Url{},
        .id = EmoteId{id},
    });
}

}  // namespace

void WydiosBadges::initialize()
{
    this->refreshTimer_.setInterval(REFRESH_INTERVAL);
    QObject::connect(&this->refreshTimer_, &QTimer::timeout, this, [this] {
        this->reload();
    });
    this->refreshTimer_.start();
    getSettings()->showBadgesWydios.connect(
        [this](bool) {
            this->reload();
        },
        this->signalHolder_);
}

std::vector<std::shared_ptr<const Emote>> WydiosBadges::getBadges(
    const UserId &userID)
{
    std::shared_lock lock(this->mutex_);
    return this->users_.value(userID.string);
}

bool WydiosBadges::applyPayload(const QByteArray &payload)
{
    if (payload.isEmpty() || payload.size() > MAX_PAYLOAD_SIZE)
    {
        return false;
    }

    const auto root = QJsonDocument::fromJson(payload).object();
    const auto badges = root["data"]["badges"];
    if (root["error"].toBool() || !badges.isArray())
    {
        return false;
    }

    QHash<QString, std::vector<std::shared_ptr<const Emote>>> users;
    for (const auto value : badges.toArray())
    {
        const auto object = value.toObject();
        const auto badge = makeBadge(object);
        if (!badge)
        {
            continue;
        }
        for (const auto user : object["users"].toArray())
        {
            const auto id = user.toString();
            if (validUserId(id))
            {
                users[id].push_back(badge);
            }
        }
    }

    std::unique_lock lock(this->mutex_);
    this->users_ = std::move(users);
    return true;
}

void WydiosBadges::reload()
{
    // Nothing is asked for while they're off
    if (!getSettings()->showBadgesWydios)
    {
        return;
    }
    NetworkRequest(QUrl(QString::fromLatin1(BADGES_URL)))
        .header("Accept", "application/json")
        .maximumResponseSize(MAX_PAYLOAD_SIZE)
        .timeout(15000)
        .caller(this)
        .onSuccess([this](const NetworkResult &result) {
            if (!this->applyPayload(result.getData()))
            {
                qCWarning(chatterinoApp) << "[Wydios] Invalid badge list";
                return;
            }
            this->badgesUpdated.invoke();
        })
        .onError([](const NetworkResult &result) {
            qCWarning(chatterinoApp)
                << "[Wydios] Badge list failed:" << result.formatError();
        })
        .execute();
}

}  // namespace chatterino
