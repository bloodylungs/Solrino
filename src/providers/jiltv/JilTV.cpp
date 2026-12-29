#include "providers/jiltv/JilTV.hpp"

#include "Application.hpp"
#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "common/QLogging.hpp"
#include "messages/Image.hpp"
#include "messages/ImageSet.hpp"
#include "providers/seventv/paints/Paint.hpp"
#include "providers/seventv/SeventvPaints.hpp"
#include "providers/twitch/TwitchChannel.hpp"
#include "providers/twitch/TwitchIrcServer.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"
#include "util/PostToThread.hpp"

#include <pajlada/signals/signalholder.hpp>
#include <QJsonDocument>
#include <QPainter>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <mutex>
#include <utility>
#include <vector>

namespace chatterino {

namespace {

using namespace Qt::Literals::StringLiterals;

constexpr auto API = "https://api.jiltv.app/v1";
constexpr qsizetype MAX_BYTES = 8 * 1024 * 1024;

constexpr int FIRST_REQUEST_MS = 4000;
constexpr int CATALOG_REFRESH_MS = 30 * 60 * 1000;
/// JilTV allows 600 requests a minute. Two every 600ms is at most 200.
constexpr int LOOKUP_EVERY_MS = 600;
constexpr int MAX_LOOKUPS_IN_FLIGHT = 4;
constexpr int LOGINS_PER_LOOKUP = 100;
constexpr int LOOK_SECONDS = 15 * 60;
constexpr int FAILED_LOOK_SECONDS = 2 * 60;
constexpr qsizetype MAX_LOOKS = 60'000;

/// Pictures only from JilTV's own sites
bool isTheirAddress(const QString &address)
{
    const QUrl url(address, QUrl::StrictMode);
    return address.size() <= 2048 && url.isValid() &&
           url.scheme() == u"https"_s &&
           (url.host() == u"jiltv.app"_s ||
            url.host().endsWith(u".jiltv.app"_s)) &&
           url.userInfo().isEmpty();
}

bool isId(const QString &id)
{
    static const QRegularExpression valid(u"^[0-9A-Za-z]{1,40}$"_s);
    return valid.match(id).hasMatch();
}

bool isLogin(const QString &login)
{
    static const QRegularExpression valid(u"^[a-z0-9_]{1,25}$"_s);
    return valid.match(login).hasMatch();
}

/// "#rrggbbaa", the way JilTV writes colors
QColor colorOf(const QString &text)
{
    if (text.size() != 9)
    {
        return QColor(text);
    }
    QColor color(text.left(7));
    bool ok = false;
    const int alpha = text.mid(7).toInt(&ok, 16);
    if (!color.isValid() || !ok)
    {
        return {};
    }
    color.setAlpha(alpha);
    return color;
}

bool wantsLooks()
{
    return getSettings()->showBadgesJilTV || getSettings()->showJilTVPaints;
}

bool wantsPersonalEmotes()
{
    return getSettings()->enableJilTVPersonalEmotes;
}

/// A JilTV paint: one picture with the whole paint in it, stretched over the
/// name or repeated along it. See-through parts show the name's own color.
class JilTVPaint final : public Paint
{
public:
    JilTVPaint(QString name, QString id, ImagePtr image, bool tiled,
               std::vector<PaintDropShadow> shadows)
        : Paint(std::move(name), std::move(id))
        , image_(std::move(image))
        , tiled_(tiled)
        , shadows_(std::move(shadows))
    {
    }

    QBrush asBrush(QColor userColor, QRectF drawingRect) const override
    {
        const auto picture = this->image_->pixmapOrLoad();
        const auto size = drawingRect.size().toSize();
        if (!picture || picture->isNull() || size.isEmpty())
        {
            return {userColor};
        }
        QPixmap target(size);
        target.fill(userColor);
        {
            QPainter painter(&target);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            const double width =
                this->tiled_ ? std::max(1.0, double(picture->width()) *
                                                 size.height() /
                                                 picture->height())
                             : double(size.width());
            for (double x = 0; x < size.width(); x += width)
            {
                painter.drawPixmap(QRectF(x, 0, width, size.height()),
                                   *picture, QRectF(picture->rect()));
            }
        }
        return {target};
    }

    const std::vector<PaintDropShadow> &getDropShadows() const override
    {
        return this->shadows_;
    }

    bool animated() const override
    {
        return this->image_->animated();
    }

    bool loaded() const override
    {
        return this->image_->loaded();
    }

    bool failed() const override
    {
        return this->image_->isEmpty();
    }

    void ensureLoaded(bool retry) const override
    {
        if (retry)
        {
            this->image_->retryLoad();
        }
        else
        {
            this->image_->load();
        }
    }

protected:
    qint64 sourcePixmapCacheKey() const override
    {
        const auto picture = this->image_->pixmapOrLoad();
        return picture ? picture->cacheKey() : 0;
    }

private:
    const ImagePtr image_;
    const bool tiled_;
    const std::vector<PaintDropShadow> shadows_;
};

std::shared_ptr<Paint> parsePaint(const QJsonObject &paint)
{
    const auto id = paint["id"].toString();
    const auto name = paint["name"].toString().trimmed().left(80);
    const auto texture = paint["texture"].toObject();
    const auto url = texture["url"].toString();
    if (!isId(id) || name.isEmpty() || !isTheirAddress(url))
    {
        return nullptr;
    }

    const auto data = paint["data"].toObject();
    std::vector<PaintDropShadow> shadows;
    // The outline, as a tight glow in its color
    const auto stroke = data["stroke"].toObject();
    const auto strokeColor = colorOf(stroke["color"].toString());
    const auto strokeWidth = stroke["width"].toDouble();
    if (strokeColor.isValid() && strokeWidth > 0)
    {
        shadows.emplace_back(0.F, 0.F,
                             float(std::clamp(strokeWidth, 0.5, 4.0)),
                             strokeColor);
    }
    for (const auto &value : data["shadows"].toArray())
    {
        const auto shadow = value.toObject();
        const auto color = colorOf(shadow["color"].toString());
        if (color.isValid() && shadows.size() < 6)
        {
            shadows.emplace_back(
                float(std::clamp(shadow["x"].toDouble(), -10.0, 10.0)),
                float(std::clamp(shadow["y"].toDouble(), -10.0, 10.0)),
                float(std::clamp(shadow["blur"].toDouble(), 0.0, 20.0)),
                color);
        }
    }
    return std::make_shared<JilTVPaint>(
        name, QLatin1String(JilTV::PAINT_PREFIX) + id,
        Image::fromUrl(Url{url}, 1), texture["tile"].toBool(false),
        std::move(shadows));
}

EmotePtr parseBadge(const QJsonObject &badge, const QString &cdn)
{
    const auto id = badge["id"].toString();
    const auto name = badge["name"].toString().trimmed().left(80);
    const auto image = badge["data"].toObject()["image"].toString();
    const QString url = cdn + u"/badges/"_s + image;
    if (!isId(id) || name.isEmpty() || image.isEmpty() || !isTheirAddress(url))
    {
        return nullptr;
    }
    return std::make_shared<const Emote>(Emote{
        .name = EmoteName{u"jiltv:"_s + id},
        .images = ImageSet{Image::fromAutoscaledUrl(Url{url}, 18)},
        .tooltip = Tooltip{u"JilTV: "_s + name.toHtmlEscaped()},
        .homePage = Url{u"https://jiltv.app"_s},
        .id = EmoteId{u"jiltv:"_s + id},
    });
}

void addEmotes(EmoteMap &map, const QJsonArray &emotes, const QString &cdn,
               const QString &kind)
{
    if (!isTheirAddress(cdn))
    {
        return;
    }
    for (const auto &value : emotes)
    {
        const auto json = value.toObject();
        const auto id = json["id"].toString();
        const EmoteName name{json["name"].toString()};
        const QSize size(json["w"].toInt(), json["h"].toInt());
        if (!isId(id) || name.string.isEmpty() || name.string.size() > 100 ||
            size.isEmpty() || size.width() > 1024 || size.height() > 1024)
        {
            continue;
        }
        const QString base =
            cdn + u'/' + id + u'/' + QString::number(json["v"].toInt(1)) + u'/';
        const auto original = json["original_name"].toString();
        QString tooltip = name.string.toHtmlEscaped();
        if (!original.isEmpty() && original != name.string)
        {
            tooltip += u"<br>Alias of "_s + original.toHtmlEscaped();
        }
        tooltip += u"<br>"_s + kind + u" JilTV Emote"_s;
        map[name] = std::make_shared<const Emote>(Emote{
            .name = name,
            .images =
                ImageSet{
                    Image::fromUrl(Url{base + u"1x.webp"_s}, 1, size),
                    Image::fromUrl(Url{base + u"2x.webp"_s}, 0.5, size * 2),
                    Image::fromUrl(Url{base + u"4x.webp"_s}, 0.25, size * 4),
                },
            .tooltip = Tooltip{tooltip},
            .homePage = Url{u"https://jiltv.app/emotes/"_s + id},
            // 1 animated, 2 drawn over the emote before it
            .zeroWidth = (json["f"].toInt() & 2) != 0,
            .id = EmoteId{id},
        });
    }
}

}  // namespace

JilTV &JilTV::instance()
{
    static auto *jilTV = new JilTV();
    return *jilTV;
}

void JilTV::start()
{
    this->lookupTimer_.setInterval(LOOKUP_EVERY_MS);
    QObject::connect(&this->lookupTimer_, &QTimer::timeout, this, [this] {
        this->sendLookups();
    });

    const auto refreshChannels = [] {
        getApp()->getTwitch()->forEachChannel([](const ChannelPtr &channel) {
            if (auto *twitch = dynamic_cast<TwitchChannel *>(channel.get()))
            {
                twitch->refreshJilTVChannelEmotes();
            }
        });
    };
    const auto refresh = [this, refreshChannels] {
        this->requestCatalog();
        this->requestGlobalEmotes();
        refreshChannels();
    };
    QTimer::singleShot(FIRST_REQUEST_MS, this, [this] {
        // Channels load their own emotes when they're joined
        this->requestCatalog();
        this->requestGlobalEmotes();
    });
    auto *timer = new QTimer(this);
    timer->setTimerType(Qt::VeryCoarseTimer);
    QObject::connect(timer, &QTimer::timeout, this, refresh);
    timer->start(CATALOG_REFRESH_MS);

    static pajlada::Signals::SignalHolder holder;
    const auto toggled = [this](bool, auto) {
        if (!this->catalogLoaded_)
        {
            this->requestCatalog();
        }
        this->badgesUpdated.invoke();
        getApp()->getWindows()->invalidateChannelViewBuffers();
    };
    getSettings()->showBadgesJilTV.connect(toggled, holder, false);
    getSettings()->showJilTVPaints.connect(toggled, holder, false);
    getSettings()->enableJilTVPersonalEmotes.connect(
        [this](bool, auto) {
            // Everyone is looked up again when they next chat
            std::unique_lock lock(this->mutex_);
            this->looks_.clear();
            this->personal_.clear();
        },
        holder, false);
    getSettings()->enableJilTVEmotes.connect(
        [this, refreshChannels](bool, auto) {
            this->requestGlobalEmotes();
            refreshChannels();
        },
        holder, false);
}

void JilTV::reload()
{
    this->requestCatalog();
    // They keep what they have until the new answer arrives
    std::unique_lock lock(this->mutex_);
    for (auto &look : this->looks_)
    {
        look.expires = {};
    }
}

EmotePtr JilTV::getBadge(const QString &channelLogin, const QString &login)
{
    this->lookUp(channelLogin, login);
    if (!getSettings()->showBadgesJilTV)
    {
        return nullptr;
    }
    std::shared_lock lock(this->mutex_);
    const auto look = this->looks_.constFind(channelLogin.toLower() + u'/' +
                                             login.toLower());
    return look == this->looks_.cend() || look->badge.isEmpty()
               ? nullptr
               : this->badges_.value(look->badge);
}

std::shared_ptr<Paint> JilTV::getPaint(const QString &login) const
{
    if (!this->anyPaintWorn_ || !getSettings()->showJilTVPaints)
    {
        return nullptr;
    }
    std::shared_lock lock(this->mutex_);
    const auto id = this->paintByLogin_.value(login.toLower());
    return id.isEmpty() ? nullptr : this->paints_.value(id);
}

void JilTV::lookUp(const QString &channelLogin, const QString &login)
{
    if (!wantsLooks() && !wantsPersonalEmotes())
    {
        return;
    }
    const auto channel = channelLogin.toLower();
    const auto user = login.toLower();
    const QString key = channel + u'/' + user;
    const auto now = QDateTime::currentDateTimeUtc();
    {
        std::shared_lock lock(this->mutex_);
        const auto look = this->looks_.constFind(key);
        if ((look != this->looks_.cend() && look->expires.isValid() && look->expires > now) ||
            this->asked_.contains(key))
        {
            return;
        }
    }
    if (!isLogin(channel) || !isLogin(user))
    {
        return;
    }
    {
        std::unique_lock lock(this->mutex_);
        if (this->asked_.contains(key))
        {
            return;
        }
        this->asked_.insert(key);
        auto &waiting = this->waiting_[channel];
        if (waiting.isEmpty())
        {
            this->waitingChannels_.append(channel);
        }
        waiting.append(user);
    }
    postToThread([this] {
        if (!this->lookupTimer_.isActive())
        {
            this->lookupTimer_.start();
        }
    });
}

void JilTV::sendLookups()
{
    const auto now = QDateTime::currentDateTimeUtc();
    if (this->lookupsInFlight_ >= MAX_LOOKUPS_IN_FLIGHT ||
        (this->lookupsPausedUntil_.isValid() &&
         this->lookupsPausedUntil_ > now))
    {
        return;
    }

    QString channel;
    QStringList logins;
    {
        std::unique_lock lock(this->mutex_);
        if (this->waitingChannels_.isEmpty())
        {
            this->lookupTimer_.stop();
            return;
        }
        // Channels take turns, so a busy one doesn't hold up the rest
        channel = this->waitingChannels_.takeFirst();
        auto &waiting = this->waiting_[channel];
        logins = waiting.mid(0, LOGINS_PER_LOOKUP);
        waiting.remove(0, logins.size());
        if (waiting.isEmpty())
        {
            this->waiting_.remove(channel);
        }
        else
        {
            this->waitingChannels_.append(channel);
        }
    }

    if (wantsPersonalEmotes())
    {
        this->requestPersonalEmotes(channel, logins);
    }
    if (wantsLooks())
    {
        this->requestLooks(channel, logins);
    }
    else
    {
        // Remembers that they've been asked about
        this->storeLooks(channel, logins, {});
    }
}

std::shared_ptr<const EmoteMap> JilTV::personalEmotes(
    const QString &channelLogin, const QString &login) const
{
    if (!wantsPersonalEmotes())
    {
        return nullptr;
    }
    std::shared_lock lock(this->mutex_);
    return this->personal_.isEmpty()
               ? nullptr
               : this->personal_.value(channelLogin.toLower() + u'/' +
                                       login.toLower());
}

void JilTV::requestPersonalEmotes(const QString &channel,
                                  const QStringList &logins)
{
    QUrl url(QLatin1String(API) + u"/personal-emotes/twitch"_s);
    QUrlQuery query;
    query.addQueryItem(u"logins"_s, logins.join(u','));
    query.addQueryItem(u"channel"_s, channel);
    url.setQuery(query);

    this->lookupsInFlight_++;
    NetworkRequest(url)
        .header("Accept", "application/json")
        .timeout(10000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([this, channel, logins](const NetworkResult &result) {
            const auto root = result.parseJson();
            const auto users = root["users"].toObject();
            const auto cdn = root["cdn"].toString();
            for (const auto &login : logins)
            {
                const QString key = channel + u'/' + login;
                EmoteMap emotes;
                addEmotes(emotes, users[login].toArray(), cdn, u"Personal"_s);
                if (emotes.empty() || !wantsPersonalEmotes())
                {
                    std::unique_lock lock(this->mutex_);
                    this->personal_.remove(key);
                    continue;
                }
                auto map = std::make_shared<const EmoteMap>(std::move(emotes));
                {
                    std::unique_lock lock(this->mutex_);
                    this->personal_.insert(key, map);
                }
                // The message that made us ask has them as plain words
                const auto open =
                    getApp()->getTwitch()->getChannelOrEmpty(channel);
                if (!open->isEmpty())
                {
                    open->upsertPersonalSeventvEmotes(login, map);
                }
            }
        })
        .onError([this, channel, logins](const NetworkResult &result) {
            qCWarning(chatterinoApp)
                << "[JilTV] Loading personal emotes failed:"
                << result.formatError();
            this->lookupFailed(channel, logins);
        })
        .finally([this] {
            this->lookupsInFlight_--;
        })
        .execute();
}

void JilTV::lookupFailed(const QString &channel, const QStringList &logins)
{
    // Give it a minute when it's busy or down
    const auto now = QDateTime::currentDateTimeUtc();
    this->lookupsPausedUntil_ = now.addSecs(60);
    std::unique_lock lock(this->mutex_);
    for (const auto &login : logins)
    {
        const QString key = channel + u'/' + login;
        this->asked_.remove(key);
        this->looks_[key].expires = now.addSecs(FAILED_LOOK_SECONDS);
    }
}

void JilTV::requestLooks(const QString &channel, const QStringList &logins)
{
    QUrl url(QLatin1String(API) + u"/cosmetics/twitch"_s);
    QUrlQuery query;
    query.addQueryItem(u"logins"_s, logins.join(u','));
    query.addQueryItem(u"channel"_s, channel);
    url.setQuery(query);

    this->lookupsInFlight_++;
    NetworkRequest(url)
        .header("Accept", "application/json")
        .timeout(10000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([this, channel, logins](const NetworkResult &result) {
            this->storeLooks(channel, logins,
                             result.parseJson()["users"].toObject());
        })
        .onError([this, channel, logins](const NetworkResult &result) {
            qCWarning(chatterinoApp) << "[JilTV] Looking up chatters failed:"
                                     << result.formatError();
            this->lookupFailed(channel, logins);
        })
        .finally([this] {
            this->lookupsInFlight_--;
        })
        .execute();
}

void JilTV::storeLooks(const QString &channel, const QStringList &logins,
                       const QJsonObject &users)
{
    const auto now = QDateTime::currentDateTimeUtc();
    bool badgesChanged = false;
    QStringList paintsChanged;
    {
        std::unique_lock lock(this->mutex_);
        if (this->looks_.size() > MAX_LOOKS)
        {
            this->looks_.removeIf([&now](const auto &entry) {
                return entry.value().expires <= now;
            });
            this->personal_.removeIf([this](const auto &entry) {
                return !this->looks_.contains(entry.key());
            });
        }
        for (const auto &login : logins)
        {
            const QString key = channel + u'/' + login;
            const auto worn = users[login].toObject();
            const auto badge = worn["b"].toString();
            const auto paint = worn["p"].toString();
            this->asked_.remove(key);
            auto &look = this->looks_[key];
            badgesChanged = badgesChanged || look.badge != badge;
            look = {badge, paint, now.addSecs(LOOK_SECONDS)};
            if (this->paintByLogin_.value(login) == paint)
            {
                continue;
            }
            paintsChanged.append(login);
            if (paint.isEmpty())
            {
                this->paintByLogin_.remove(login);
            }
            else
            {
                this->paintByLogin_.insert(login, paint);
            }
        }
        this->anyPaintWorn_ = !this->paintByLogin_.isEmpty();
    }
    if (badgesChanged)
    {
        this->badgesUpdated.invoke();
    }
    if (!paintsChanged.isEmpty())
    {
        for (const auto &login : paintsChanged)
        {
            getApp()->getSeventvPaints()->paintChanged.invoke(login, false);
        }
        getApp()->getWindows()->invalidateChannelViewBuffers();
    }
}

void JilTV::requestCatalog()
{
    // Nothing is asked of JilTV while its badges and paints are off
    if (!wantsLooks())
    {
        return;
    }
    NetworkRequest(QUrl(QLatin1String(API) + u"/cosmetics/catalog"_s))
        .header("Accept", "application/json")
        .timeout(20000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([this](const NetworkResult &result) {
            if (!this->applyCatalog(result.getData()))
            {
                qCWarning(chatterinoApp)
                    << "[JilTV] Ignoring an invalid list of cosmetics.";
            }
        })
        .onError([](const NetworkResult &result) {
            qCWarning(chatterinoApp) << "[JilTV] Loading cosmetics failed:"
                                     << result.formatError();
        })
        .execute();
}

bool JilTV::applyCatalog(const QByteArray &payload)
{
    const auto root = QJsonDocument::fromJson(payload).object();
    const auto cdn = root["cdn"].toString();
    if (!root["paints"].isArray() || !root["badges"].isArray() ||
        !isTheirAddress(cdn))
    {
        return false;
    }
    QHash<QString, EmotePtr> badges;
    for (const auto &value : root["badges"].toArray())
    {
        const auto json = value.toObject();
        if (auto badge = parseBadge(json, cdn))
        {
            badges.insert(json["id"].toString(), std::move(badge));
        }
    }
    QHash<QString, std::shared_ptr<Paint>> paints;
    for (const auto &value : root["paints"].toArray())
    {
        const auto json = value.toObject();
        if (auto paint = parsePaint(json))
        {
            paints.insert(json["id"].toString(), std::move(paint));
        }
    }
    const bool first = !this->catalogLoaded_.exchange(true);
    {
        std::unique_lock lock(this->mutex_);
        this->badges_ = std::move(badges);
        this->paints_ = std::move(paints);
    }
    if (first)
    {
        this->badgesUpdated.invoke();
        getApp()->getWindows()->invalidateChannelViewBuffers();
    }
    return true;
}

void JilTV::requestGlobalEmotes()
{
    if (!getSettings()->enableJilTVEmotes)
    {
        this->global_.set(std::make_shared<const EmoteMap>());
        return;
    }
    NetworkRequest(QUrl(QLatin1String(API) + u"/sets/global"_s))
        .header("Accept", "application/json")
        .timeout(20000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([this](const NetworkResult &result) {
            const auto root = result.parseJson();
            EmoteMap all;
            for (const auto &set : root["sets"].toArray())
            {
                addEmotes(all, set.toObject()["emotes"].toArray(),
                          root["cdn"].toString(), u"Global"_s);
            }
            this->global_.set(std::make_shared<const EmoteMap>(std::move(all)));
        })
        .execute();
}

std::shared_ptr<const EmoteMap> JilTV::globalEmotes() const
{
    return this->global_.get();
}

std::optional<EmotePtr> JilTV::globalEmote(const EmoteName &name) const
{
    const auto emotes = this->global_.get();
    const auto it = emotes->find(name);
    if (it == emotes->end())
    {
        return std::nullopt;
    }
    return it->second;
}

void JilTV::loadChannelEmotes(
    const QString &channelId,
    std::function<void(std::shared_ptr<const EmoteMap>)> callback)
{
    NetworkRequest(QUrl(QLatin1String(API) + u"/channels/twitch/"_s +
                        channelId + u"/bootstrap"_s))
        .header("Accept", "application/json")
        .timeout(20000)
        .maximumResponseSize(MAX_BYTES)
        .caller(this)
        .onSuccess([callback](const NetworkResult &result) {
            const auto root = result.parseJson();
            EmoteMap emotes;
            addEmotes(emotes, root["set"].toObject()["emotes"].toArray(),
                      root["cdn"].toString(), u"Channel"_s);
            callback(std::make_shared<const EmoteMap>(std::move(emotes)));
        })
        .onError([callback](const NetworkResult &result) {
            // 404: this channel isn't on JilTV
            if (result.status() == 404)
            {
                callback(std::make_shared<const EmoteMap>());
            }
        })
        .execute();
}

}  // namespace chatterino
