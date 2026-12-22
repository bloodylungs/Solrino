#include "providers/forkbadges/ForkBadges.hpp"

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
#include <optional>
#include <utility>

namespace chatterino {

namespace {

using namespace Qt::Literals::StringLiterals;

using App = ForkBadges::App;
using Wearers = QHash<QString, std::shared_ptr<const Emote>>;

struct Source {
    App app;
    const char *key;
    const char *name;
    const char *list;
    const char *homePage;
    BoolSetting Settings::*setting;
};

const std::array<Source, ForkBadges::APP_COUNT> SOURCES{{
    {App::Limerino, "li", "Limerino", "https://api.limerino.com/v1/badges/all",
     "https://limerino.com", &Settings::showBadgesLimerino},
    {App::Chatsen, "cs", "Chatsen", "https://api.chatsen.app/account/badges",
     "https://chatsen.app", &Settings::showBadgesChatsen},
    {App::DankChat, "dc", "DankChat", "https://flxrs.com/api/badges",
     "https://github.com/flex3r/DankChat", &Settings::showBadgesDankChat},
    {App::Chatty, "ct", "Chatty", "https://tduva.com/res/badges",
     "https://chatty.github.io", &Settings::showBadgesChatty},
}};

constexpr qsizetype MAX_BYTES = 8 * 1024 * 1024;
constexpr int FIRST_REQUEST_MS = 5500;
constexpr int REFRESH_MS = 30 * 60 * 1000;

const Source &sourceOf(App app)
{
    return SOURCES[static_cast<size_t>(app)];
}

/// Pictures only over https, from where these apps keep them
bool isTheirPicture(const QString &address)
{
    static const QStringList hosts{
        u"api.limerino.com"_s, u"api.chatsen.app"_s,
        u"raw.githubusercontent.com"_s, u"api.dank.chat"_s, u"flxrs.com"_s,
        u"tduva.com"_s,
    };
    const QUrl url(address, QUrl::StrictMode);
    return address.size() <= 2048 && url.isValid() &&
           url.scheme() == u"https"_s && hosts.contains(url.host()) &&
           url.userInfo().isEmpty();
}

std::shared_ptr<const Emote> makeBadge(App app, const QString &id,
                                       const QString &title,
                                       const QString &picture)
{
    const auto &source = sourceOf(app);
    const auto name = title.trimmed().left(80);
    if (id.isEmpty() || id.size() > 128 || name.isEmpty() ||
        !isTheirPicture(picture))
    {
        return nullptr;
    }
    const QString fullId = QLatin1String(source.key) + u"-app:"_s + id;
    return std::make_shared<const Emote>(Emote{
        .name = EmoteName{fullId},
        .images = ImageSet{Image::fromAutoscaledUrl(Url{picture}, 18)},
        .tooltip = Tooltip{name.toHtmlEscaped()},
        .homePage = Url{QString::fromLatin1(source.homePage)},
        .id = EmoteId{fullId},
    });
}

void addWearers(Wearers &wearers, const QJsonArray &people,
                const std::shared_ptr<const Emote> &badge)
{
    if (badge == nullptr)
    {
        return;
    }
    for (const auto &value : people)
    {
        // IDs are text in some lists and numbers in others
        const auto who = value.toVariant().toString().trimmed().toLower();
        if (!who.isEmpty() && who.size() <= 25 && !wearers.contains(who))
        {
            wearers.insert(who, badge);
        }
    }
}

std::optional<Wearers> parseLimerino(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isArray() || !root["users"].isObject())
    {
        return std::nullopt;
    }
    Wearers badges;
    for (const auto &value : root["badges"].toArray())
    {
        const auto data = value.toObject()["data"].toObject();
        const auto host = data["host"].toObject();
        // The sharpest picture that isn't bigger than needed
        QString file;
        int width = 0;
        for (const auto &entry : host["files"].toArray())
        {
            const auto candidate = entry.toObject();
            const int size = candidate["width"].toInt();
            if (candidate["format"].toString() == u"WEBP"_s && size > width &&
                size <= 36)
            {
                file = candidate["name"].toString();
                width = size;
            }
        }
        const auto id = data["id"].toString();
        auto badge = makeBadge(
            App::Limerino, id, data["tooltip"].toString(),
            u"https:"_s + host["url"].toString() + u'/' + file);
        if (badge)
        {
            badges.insert(id, std::move(badge));
        }
    }

    Wearers wearers;
    const auto users = root["users"].toObject();
    for (auto it = users.begin(); it != users.end(); ++it)
    {
        for (const auto &id : it.value().toArray())
        {
            if (const auto badge = badges.value(id.toString()))
            {
                wearers.insert(it.key(), badge);
                break;
            }
        }
    }
    return wearers;
}

std::optional<Wearers> parseChatsen(const QJsonDocument &json)
{
    if (!json.isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &value : json.array())
    {
        const auto badge = value.toObject();
        const auto pictures = badge["mipmap"].toArray();
        addWearers(wearers, badge["users"].toArray(),
                   makeBadge(App::Chatsen, badge["id"].toString(),
                             badge["name"].toString(),
                             pictures.isEmpty() ? QString()
                                                : pictures.last().toString()));
    }
    return wearers;
}

std::optional<Wearers> parseDankChat(const QJsonDocument &json)
{
    if (!json.isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &value : json.array())
    {
        const auto badge = value.toObject();
        const auto type = badge["type"].toString();
        addWearers(wearers, badge["users"].toArray(),
                   makeBadge(App::DankChat, type, type,
                             badge["url"].toString()));
    }
    return wearers;
}

std::optional<Wearers> parseChatty(const QJsonDocument &json)
{
    if (!json.isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &value : json.array())
    {
        // The list also has badges of FFZ and others, which are shown already
        const auto badge = value.toObject();
        if (badge["id"].toString() != u"chatty"_s)
        {
            continue;
        }
        auto picture = badge["image_url_4"].toString();
        if (picture.startsWith(u"//"_s))
        {
            picture.prepend(u"https:"_s);
        }
        addWearers(wearers, badge["usernames"].toArray(),
                   makeBadge(App::Chatty, badge["version"].toString(),
                             badge["meta_title"].toString(), picture));
    }
    return wearers;
}

std::optional<Wearers> parse(App app, const QByteArray &payload)
{
    const auto json = QJsonDocument::fromJson(payload);
    switch (app)
    {
        case App::Limerino:
            return parseLimerino(json);
        case App::Chatsen:
            return parseChatsen(json);
        case App::DankChat:
            return parseDankChat(json);
        case App::Chatty:
            return parseChatty(json);
    }
    return std::nullopt;
}

}  // namespace

ForkBadges &ForkBadges::instance()
{
    static auto *badges = new ForkBadges();
    return *badges;
}

void ForkBadges::start()
{
    const auto requestAll = [this] {
        for (const auto &source : SOURCES)
        {
            this->request(source.app);
        }
    };
    QTimer::singleShot(FIRST_REQUEST_MS, this, requestAll);
    auto *timer = new QTimer(this);
    timer->setTimerType(Qt::VeryCoarseTimer);
    QObject::connect(timer, &QTimer::timeout, this, requestAll);
    timer->start(REFRESH_MS);

    static pajlada::Signals::SignalHolder holder;
    for (const auto &source : SOURCES)
    {
        (getSettings()->*source.setting)
            .connect(
                [this, app = source.app](bool on, auto) {
                    if (on)
                    {
                        this->request(app);
                    }
                    this->badgesUpdated.invoke();
                },
                holder, false);
    }
}

std::vector<ForkBadges::Badge> ForkBadges::getBadges(const QString &userId,
                                                     const QString &login) const
{
    std::vector<Badge> found;
    std::shared_lock lock(this->mutex_);
    for (const auto &source : SOURCES)
    {
        const auto &wearers = this->wearers_[static_cast<size_t>(source.app)];
        if (wearers.isEmpty() || !(getSettings()->*source.setting))
        {
            continue;
        }
        if (auto badge = wearers.value(
                source.app == App::Chatty ? login.toLower() : userId))
        {
            found.push_back({QString::fromLatin1(source.key), badge});
        }
    }
    return found;
}

QString ForkBadges::keyOf(const Emote &emote)
{
    for (const auto &source : SOURCES)
    {
        if (emote.name.string.startsWith(QLatin1String(source.key) +
                                         u"-app:"_s))
        {
            return QString::fromLatin1(source.key);
        }
    }
    return {};
}

QString ForkBadges::nameOfKey(const QString &key)
{
    for (const auto &source : SOURCES)
    {
        if (key == QLatin1String(source.key))
        {
            return QString::fromLatin1(source.name);
        }
    }
    return {};
}

void ForkBadges::request(App app)
{
    const auto &source = sourceOf(app);
    if (!(getSettings()->*source.setting))
    {
        return;
    }
    NetworkRequest(QString::fromLatin1(source.list))
        .header("Accept", "application/json")
        .timeout(20000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([this, app](const NetworkResult &result) {
            const auto at = static_cast<size_t>(app);
            const auto data = result.getData();
            if (data == this->lastPayloads_[at])
            {
                return;
            }
            auto wearers = parse(app, data);
            if (!wearers)
            {
                qCWarning(chatterinoApp) << "Ignoring an invalid badge list of"
                                         << sourceOf(app).name;
                return;
            }
            this->lastPayloads_[at] = data;
            {
                std::unique_lock lock(this->mutex_);
                this->wearers_[at] = std::move(*wearers);
            }
            this->badgesUpdated.invoke();
        })
        .onError([app](const NetworkResult &result) {
            qCWarning(chatterinoApp)
                << "Loading badges failed for" << sourceOf(app).name << ":"
                << result.formatError();
        })
        .execute();
}

}  // namespace chatterino
