#include "providers/forkbadges/ForkBadges.hpp"

#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "common/QLogging.hpp"
#include "messages/Emote.hpp"
#include "messages/Image.hpp"
#include "messages/ImageSet.hpp"
#include "singletons/Settings.hpp"

#include <pajlada/signals/signalholder.hpp>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <initializer_list>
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
    /// Where the badges themselves are, if the list only says who has them
    const char *catalog = nullptr;
};

const std::array<Source, ForkBadges::APP_COUNT> SOURCES{{
    {App::Limerino, "li", "Limerino", "https://api.limerino.com/v1/badges/all",
     "https://limerino.com", &Settings::showBadgesLimerino},
    {App::Chatsen, "cs", "Chatsen", "https://api.chatsen.app/account/badges",
     "https://chatsen.app", &Settings::showBadgesChatsen},
    {App::ChatsenOld, "cs", "Chatsen",
     "https://raw.githubusercontent.com/chatsen/resources/master/assets/"
     "data.json",
     "https://chatsen.app", &Settings::showBadgesChatsen},
    {App::DankChat, "dc", "DankChat", "https://flxrs.com/api/badges",
     "https://github.com/flex3r/DankChat", &Settings::showBadgesDankChat},
    {App::Chatty, "ct", "Chatty", "https://tduva.com/res/badges",
     "https://chatty.github.io", &Settings::showBadgesChatty},
    {App::Satorino, "sa", "Satorino", "https://satorino.satos.cc/api/badges/v2",
     "https://satorino.satos.cc", &Settings::showBadgesSatorino},
    {App::Moddex, "md", "Moddex", "https://api.moddex.tv/v1/chat-badges",
     "https://moddex.tv", &Settings::showBadgesModdex},
    {App::PolandBot, "pb", "PolandBOT", "https://devpoland.xyz/api/roles",
     "https://devpoland.xyz", &Settings::showBadgesPolandBot},
    {App::Pears, "pe", "Pears", "https://pears.fyi/api/badges/supporters",
     "https://pears.fyi", &Settings::showBadgesPears},
    {App::UChat, "uc", "UChat", "https://unii.molto.lol/badges",
     "https://unii.dev", &Settings::showBadgesUChat},
    {App::BChat, "bc", "BChat", "https://www.itsbr0dyy.dev/api/badges",
     "https://www.itsbr0dyy.dev", &Settings::showBadgesBChat},
    {App::Enhancer, "en", "Enhancer",
     "https://api.enhancer.at/v1/channel/twitch/global/aggregate",
     "https://enhancer.at", &Settings::showBadgesEnhancer},
    {App::SevenOverlay, "7o", "7Overlay",
     "https://7overlay.com/api/public/badges/all", "https://7overlay.com",
     &Settings::showBadgesSevenOverlay},
    {App::Folhinha, "fo", "FolhinhaBot", "https://api.folhinhabot.com/plus",
     "https://folhinhabot.com", &Settings::showBadgesFolhinha},
    {App::Turteg, "tg", "TurtegBot",
     "https://turteg-api.xslash.ovh/v1/ffz/badges", "https://turteg.xslash.ovh",
     &Settings::showBadgesTurteg},
    {App::Betterino, "bo", "Betterino", "https://api.ddrx.at/v1/badges/all",
     "https://betterino.com", &Settings::showBadgesBetterino},
    {App::Twir, "tw", "Twir", "https://twir.app/api/v1/public/badges",
     "https://twir.app", &Settings::showBadgesTwir},
    {App::CyexDeck, "cx", "cyex", "https://api.cyex.app/badges/v1/users",
     "https://cyex.app", &Settings::showBadgesCyex,
     "https://api.cyex.app/badges/v1/badges"},
}};

constexpr qsizetype MAX_BYTES = 8 * 1024 * 1024;
constexpr int FIRST_REQUEST_MS = 5500;
constexpr int REFRESH_MS = 30 * 60 * 1000;
// Some of these pictures are big animations, so they're kept a while rather
// than read again each time they scroll back into view
constexpr auto KEEP_PICTURES = std::chrono::minutes(4);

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
        u"tduva.com"_s, u"satorino.satos.cc"_s,
        u"moddex.tv"_s, u"devpoland.xyz"_s, u"pears.fyi"_s, u"unii.dev"_s,
        u"www.itsbr0dyy.dev"_s, u"cdn.enhancer.at"_s, u"7overlay.com"_s,
        u"folhinhabot.com"_s, u"i.xslash.ovh"_s,
        u"cdn.ddrx.at"_s, u"s3.twir.app"_s, u"api.cyex.app"_s,
        u"cdn.cyex.tv"_s, u"eloward-cdn.unleashai.workers.dev"_s,
    };
    const QUrl url(address, QUrl::StrictMode);
    return address.size() <= 2048 && url.isValid() &&
           url.scheme() == u"https"_s && hosts.contains(url.host()) &&
           url.userInfo().isEmpty();
}

std::shared_ptr<const Emote> makeBadge(const char *key, const char *homePage,
                                       const QString &id, const QString &title,
                                       const QString &picture)
{
    const auto name = title.trimmed().left(80);
    if (id.isEmpty() || id.size() > 128 || name.isEmpty() ||
        !isTheirPicture(picture))
    {
        return nullptr;
    }
    const QString fullId = QLatin1String(key) + u"-app:"_s + id;
    const auto image = Image::fromAutoscaledUrl(Url{picture}, 18);
    image->setFrameCacheLifetime(KEEP_PICTURES);
    return std::make_shared<const Emote>(Emote{
        .name = EmoteName{fullId},
        .images = ImageSet{image},
        .tooltip = Tooltip{name.toHtmlEscaped()},
        .homePage = Url{QString::fromLatin1(homePage)},
        .id = EmoteId{fullId},
    });
}

std::shared_ptr<const Emote> makeBadge(App app, const QString &id,
                                       const QString &title,
                                       const QString &picture)
{
    const auto &source = sourceOf(app);
    return makeBadge(source.key, source.homePage, id, title, picture);
}

/// For lists whose titles don't say which app the badge is from
QString withAppName(const char *app, const QString &title)
{
    const auto name = QString::fromLatin1(app);
    return title.contains(name, Qt::CaseInsensitive)
               ? title
               : (name + u' ' + title).trimmed();
}

/// The first of these that isn't empty
QString firstOf(const QJsonObject &object,
                std::initializer_list<QLatin1String> keys)
{
    for (const auto &key : keys)
    {
        if (const auto text = object[key].toString(); !text.isEmpty())
        {
            return text;
        }
    }
    return {};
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

std::optional<Wearers> parseChatsenOld(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isArray() || !root["users"].isArray())
    {
        return std::nullopt;
    }
    Wearers badges;
    for (const auto &value : root["badges"].toArray())
    {
        const auto badge = value.toObject();
        const auto name = badge["name"].toString();
        if (auto made = makeBadge(App::ChatsenOld, name,
                                  badge["title"].toString(),
                                  badge["image"].toString()))
        {
            badges.insert(name, std::move(made));
        }
    }
    Wearers wearers;
    for (const auto &value : root["users"].toArray())
    {
        const auto user = value.toObject();
        // Developer if they are one, else the last, which is the highest
        std::shared_ptr<const Emote> best;
        for (const auto &owned : user["badges"].toArray())
        {
            const auto name = owned.toObject()["badgeName"].toString();
            if (const auto badge = badges.value(name))
            {
                best = badge;
                if (name == u"developer"_s)
                {
                    break;
                }
            }
        }
        const auto id = user["id"].toString();
        if (best && !id.isEmpty())
        {
            wearers.insert(id, best);
        }
    }
    return wearers;
}

std::optional<Wearers> parseSatorino(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isObject() || !root["users"].isObject())
    {
        return std::nullopt;
    }
    const auto badges = root["badges"].toObject();
    const auto users = root["users"].toObject();
    Wearers made;
    Wearers wearers;
    for (auto it = users.begin(); it != users.end(); ++it)
    {
        for (const auto &value : it.value().toArray())
        {
            const auto id = value.toString();
            if (!made.contains(id))
            {
                const auto badge = badges[id].toObject();
                made.insert(
                    id, makeBadge(App::Satorino, id,
                                  withAppName("Satorino",
                                              badge["name"].toString()),
                                  firstOf(badge, {"image3x"_L1, "image2x"_L1,
                                                  "image1x"_L1})));
            }
            if (const auto badge = made.value(id))
            {
                wearers.insert(it.key(), badge);
                break;
            }
        }
    }
    return wearers;
}

std::optional<Wearers> parseModdex(const QJsonDocument &json)
{
    if (!json.isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &value : json.array())
    {
        const auto badge = value.toObject();
        addWearers(wearers, badge["users"].toArray(),
                   makeBadge(App::Moddex, badge["slug"].toString(),
                             withAppName("Moddex", badge["name"].toString()),
                             firstOf(badge["images"].toObject(),
                                     {"4"_L1, "2"_L1, "1"_L1})));
    }
    return wearers;
}

std::optional<Wearers> parsePolandBot(const QJsonDocument &json)
{
    if (!json.isObject())
    {
        return std::nullopt;
    }
    const auto roles = json.object();
    // Most people have several: the most special one shows. Any new role
    // comes after these.
    QStringList order{u"developer"_s,    u"admin"_s,       u"gambler_top"_s,
                      u"streamer_top"_s, u"contributor"_s, u"artist"_s,
                      u"supporter"_s,    u"streamer"_s};
    for (const auto &role : roles.keys())
    {
        if (!order.contains(role))
        {
            order.append(role);
        }
    }
    static const QRegularExpression plain(u"^[a-z0-9_-]{1,40}$"_s);
    Wearers wearers;
    for (const auto &role : order)
    {
        if (!roles[role].isArray() || !plain.match(role).hasMatch())
        {
            continue;
        }
        auto title = role;
        addWearers(wearers, roles[role].toArray(),
                   makeBadge(App::PolandBot, role,
                             u"PolandBOT "_s + title.replace(u'_', u' '),
                             u"https://devpoland.xyz/badges/"_s + role +
                                 u".avif"_s));
    }
    return wearers;
}

std::optional<Wearers> parsePears(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isArray() || !root["show"].isObject())
    {
        return std::nullopt;
    }
    Wearers badges;
    for (const auto &value : root["badges"].toArray())
    {
        const auto badge = value.toObject();
        const auto id = badge["id"].toString();
        if (auto made = makeBadge(App::Pears, id, badge["title"].toString(),
                                  badge["url"].toString()))
        {
            badges.insert(id, std::move(made));
        }
    }
    // Everyone's list holds all they have: the rarest one shows
    static const QStringList order{
        u"owner"_s,         u"superadmin"_s, u"admin"_s,   u"botmod"_s,
        u"topdonor"_s,      u"founder"_s,    u"prism"_s,   u"diamond"_s,
        u"gold"_s,          u"pink"_s,       u"founderalt"_s,
        u"translator"_s,    u"translatoralt"_s, u"supporter"_s,
        u"christmasgold"_s, u"christmas"_s,
    };
    Wearers wearers;
    const auto show = root["show"].toObject();
    for (auto it = show.begin(); it != show.end(); ++it)
    {
        std::shared_ptr<const Emote> best;
        qsizetype bestRank = order.size() + 1;
        for (const auto &value : it.value().toArray())
        {
            const auto id = value.toString();
            const auto at = order.indexOf(id);
            const auto rank = at < 0 ? order.size() : at;
            if (const auto badge = badges.value(id); badge && rank < bestRank)
            {
                best = badge;
                bestRank = rank;
            }
        }
        if (best)
        {
            wearers.insert(it.key(), best);
        }
    }
    return wearers;
}

/// One list for UChat and YAUTC, which are by the same people
std::optional<Wearers> parseUChat(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["UChat"].isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &part : {u"UChat"_s, u"YAUTC"_s})
    {
        for (const auto &value : root[part].toArray())
        {
            const auto badge = value.toObject();
            const auto pictures = badge["imgs"].toObject();
            auto picture = firstOf(
                (pictures.contains("animated"_L1) ? pictures["animated"]
                                                  : pictures["static"])
                    .toObject(),
                {"4x"_L1, "3x"_L1, "2x"_L1, "1x"_L1});
            // The list names a picture server that's missing most of them. The
            // site itself has them all, at the same place.
            picture.replace(u"https://cdn.unii.dev/"_s, u"https://unii.dev/"_s);
            addWearers(wearers, badge["users"].toArray(),
                       makeBadge(App::UChat,
                                 part + u'-' + badge["id"].toString(),
                                 badge["title"].toString(), picture));
        }
    }
    return wearers;
}

std::optional<Wearers> parseBChat(const QJsonDocument &json)
{
    if (!json.object()["badges"].isObject())
    {
        return std::nullopt;
    }
    Wearers wearers;
    const auto badges = json.object()["badges"].toObject();
    const auto add = [&](const QString &id) {
        const auto badge = badges[id].toObject();
        const auto title = badge["title"].toString();
        addWearers(wearers, badge["users"].toArray(),
                   makeBadge(App::BChat, id,
                             withAppName("BChat", title.isEmpty() ? id : title),
                             firstOf(badge["images"].toObject(),
                                     {"4x"_L1, "2x"_L1, "1x"_L1})));
    };
    // The supporter badge only for people without a rarer one
    for (const auto &id : badges.keys())
    {
        if (id != u"supporters"_s)
        {
            add(id);
        }
    }
    add(u"supporters"_s);
    return wearers;
}

std::optional<Wearers> parseEnhancer(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isArray() || !root["accounts"].isArray())
    {
        return std::nullopt;
    }
    Wearers badges;
    for (const auto &value : root["badges"].toArray())
    {
        const auto badge = value.toObject();
        const auto id = badge["badgeId"].toString();
        if (auto made =
                makeBadge(App::Enhancer, id,
                          withAppName("Enhancer", badge["name"].toString()),
                          firstOf(badge["sources"].toObject(),
                                  {"72x72"_L1, "36x36"_L1, "18x18"_L1})))
        {
            badges.insert(id, std::move(made));
        }
    }
    Wearers wearers;
    for (const auto &value : root["accounts"].toArray())
    {
        const auto account = value.toObject();
        for (const auto &id : account["badgesIds"].toArray())
        {
            if (const auto badge = badges.value(id.toString()))
            {
                wearers.insert(account["externalId"].toString(), badge);
                break;
            }
        }
    }
    return wearers;
}

std::optional<Wearers> parseSevenOverlay(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isArray() || !root["users"].isObject())
    {
        return std::nullopt;
    }
    Wearers badges;
    for (const auto &value : root["badges"].toArray())
    {
        const auto badge = value.toObject();
        if (!badge["enabled"].toBool(true))
        {
            continue;
        }
        const auto id = badge["id"].toString();
        auto picture =
            firstOf(badge["images"].toObject(), {"webp"_L1, "png"_L1});
        // The list links to big ones
        picture.replace(u"size=128"_s, u"size=64"_s);
        if (auto made = makeBadge(
                App::SevenOverlay, id,
                withAppName("7Overlay",
                            firstOf(badge, {"display_name"_L1, "name"_L1})),
                picture))
        {
            badges.insert(id, std::move(made));
        }
    }
    Wearers wearers;
    const auto users = root["users"].toObject();
    for (auto it = users.begin(); it != users.end(); ++it)
    {
        if (const auto badge = badges.value(it.value().toString()))
        {
            wearers.insert(it.key(), badge);
        }
    }
    return wearers;
}

std::optional<Wearers> parseFolhinha(const QJsonDocument &json)
{
    const auto root = json.object();
    if (!root["badges"].isObject())
    {
        return std::nullopt;
    }
    const auto pictures = root["badges"].toObject();
    Wearers made;
    const auto badge = [&](const QString &kind, const QString &title) {
        if (!made.contains(kind))
        {
            made.insert(kind, makeBadge(App::Folhinha, kind, title,
                                        firstOf(pictures[kind].toObject(),
                                                {"3"_L1, "2"_L1, "1"_L1})));
        }
        return made.value(kind);
    };
    Wearers wearers;
    const auto give = [&](const QJsonObject &user,
                          const std::shared_ptr<const Emote> &what) {
        addWearers(wearers, {user["userid"]}, what);
    };
    // The first one someone gets here is the one they keep
    for (const auto &user : root["dev"].toArray())
    {
        give(user.toObject(), badge(u"dev"_s, u"FolhinhaBot Developer"_s));
    }
    for (const auto &user : root["admins"].toArray())
    {
        give(user.toObject(), badge(u"admin"_s, u"FolhinhaBot Admin"_s));
    }
    for (const auto &value : root["plus"].toArray())
    {
        const auto user = value.toObject();
        if (user["isFounder"].toBool())
        {
            give(user, badge(u"founder"_s, u"FolhinhaBot Plus Founder"_s));
            continue;
        }
        auto kind = user["badge"].toString();
        if (!pictures.contains(kind))
        {
            kind = u"sub"_s;
        }
        // "sub12m" is someone who has had Plus for 12 months
        static const QRegularExpression months(u"^sub([0-9]{1,3})m$"_s);
        const auto match = months.match(kind);
        give(user, badge(kind, match.hasMatch()
                                   ? u"FolhinhaBot Plus, %1+ months"_s.arg(
                                         match.captured(1))
                                   : u"FolhinhaBot Plus"_s));
    }
    return wearers;
}

std::optional<Wearers> parseTurteg(const QJsonDocument &json)
{
    if (!json.object()["badges"].isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &value : json.object()["badges"].toArray())
    {
        const auto badge = value.toObject();
        addWearers(wearers, badge["users"].toArray(),
                   makeBadge(App::Turteg, badge["id"].toString(),
                             withAppName("TurtegBot", badge["title"].toString()),
                             firstOf(badge["urls"].toObject(),
                                     {"4"_L1, "3"_L1, "2"_L1, "1"_L1})));
    }
    return wearers;
}

std::optional<Wearers> parseBetterino(const QJsonDocument &json)
{
    const QJsonValue users = json.object().value("users"_L1);
    // With nobody in it, it's an empty array
    if (!users.isObject() && !users.isArray())
    {
        return std::nullopt;
    }
    Wearers made;
    Wearers wearers;
    const auto people = users.toObject();
    for (auto it = people.begin(); it != people.end(); ++it)
    {
        const auto badge = it.value().toObject()["selected_badge"].toObject();
        const auto picture = badge["url"].toString();
        if (picture.isEmpty())
        {
            continue;
        }
        if (!made.contains(picture))
        {
            // Some names go on about how to get the badge after a colon
            const auto name = badge["name"].toString().section(u':', 0, 0);
            made.insert(picture,
                        makeBadge(App::Betterino,
                                  firstOf(badge, {"variant_slug"_L1,
                                                  "badge_slug"_L1}) +
                                      u'-' + QUrl(picture).fileName(),
                                  withAppName("Betterino", name), picture));
        }
        if (const auto found = made.value(picture))
        {
            wearers.insert(it.key(), found);
        }
    }
    return wearers;
}

std::optional<Wearers> parseTwir(const QJsonDocument &json)
{
    if (!json.isArray())
    {
        return std::nullopt;
    }
    Wearers wearers;
    for (const auto &value : json.array())
    {
        const auto badge = value.toObject();
        addWearers(wearers, badge["users"].toArray(),
                   makeBadge(App::Twir, badge["id"].toString(),
                             withAppName("Twir", badge["name"].toString()),
                             badge["url"].toString()));
    }
    return wearers;
}

/// Gets the badges and who has them together, see ForkBadges::request
std::optional<Wearers> parseCyexDeck(const QJsonDocument &json)
{
    const QJsonValue list =
        json.object().value("catalog"_L1).toObject().value("badges"_L1);
    const QJsonValue users =
        json.object().value("list"_L1).toObject().value("users"_L1);
    if (!list.isArray() || !users.isObject())
    {
        return std::nullopt;
    }
    Wearers badges;
    for (const auto &value : list.toArray())
    {
        const auto badge = value.toObject();
        const auto id = badge["id"].toString();
        auto picture =
            firstOf(badge["animatedUrls"].toObject(), {"4x"_L1, "2x"_L1});
        if (picture.isEmpty())
        {
            picture = firstOf(badge["images"].toObject(), {"4x"_L1, "2x"_L1});
        }
        if (auto made = makeBadge(App::CyexDeck, id,
                                  withAppName("cyex", badge["title"].toString()),
                                  picture))
        {
            badges.insert(id, std::move(made));
        }
    }
    Wearers wearers;
    const auto people = users.toObject();
    for (auto it = people.begin(); it != people.end(); ++it)
    {
        for (const auto &owned : it.value().toArray())
        {
            if (const auto badge =
                    badges.value(owned.toObject()["id"].toString()))
            {
                wearers.insert(it.key(), badge);
                break;
            }
        }
    }
    return wearers;
}

/// Asks about the people chatting, for apps without a list. Slowly, a few at a
/// time, and remembers the answers for a while.
class ChatterLookup final : public QObject
{
public:
    using Badge = std::shared_ptr<const Emote>;
    using Answer = std::function<void(std::optional<QHash<QString, Badge>>)>;
    using Ask = std::function<void(const QStringList &, QObject *, Answer)>;

    ChatterLookup(const char *key, const char *name,
                  BoolSetting Settings::*setting, int atOnce, int everyMs,
                  Ask ask)
        : key(key)
        , name(name)
        , setting(setting)
        , atOnce_(atOnce)
        , ask_(std::move(ask))
    {
        this->timer_.setInterval(everyMs);
        QObject::connect(&this->timer_, &QTimer::timeout, this, [this] {
            this->send();
        });
    }

    const char *key;
    const char *name;
    BoolSetting Settings::*setting;
    std::function<void()> changed;

    Badge badgeOf(const QString &who) const
    {
        std::shared_lock lock(this->mutex_);
        return this->known_.value(who).badge;
    }

    /// Everyone is asked about again when they're next seen. They keep the
    /// badge they have until the new answer arrives.
    void forget()
    {
        std::unique_lock lock(this->mutex_);
        for (auto &known : this->known_)
        {
            known.until = 0;
        }
        this->pausedUntil_ = 0;
    }

    void lookUp(const QString &who)
    {
        if (who.isEmpty() || !(getSettings()->*this->setting))
        {
            return;
        }
        {
            std::shared_lock lock(this->mutex_);
            const auto found = this->known_.constFind(who);
            if ((found != this->known_.cend() &&
                 found->until > QDateTime::currentMSecsSinceEpoch()) ||
                this->queued_.contains(who) ||
                this->queue_.size() >= QUEUE_MAX)
            {
                return;
            }
        }
        {
            std::unique_lock lock(this->mutex_);
            if (this->queued_.contains(who))
            {
                return;
            }
            this->queued_.insert(who);
            this->queue_.append(who);
        }
        // Chats can be built away from the main thread
        QMetaObject::invokeMethod(this, [this] {
            if (!this->timer_.isActive())
            {
                this->timer_.start();
            }
        });
    }

private:
    static constexpr qsizetype QUEUE_MAX = 2000;
    static constexpr qsizetype KNOWN_MAX = 30000;
    static constexpr qint64 GOOD_MS = 30LL * 60 * 1000;
    static constexpr qint64 PAUSE_MS = 5LL * 60 * 1000;

    struct Known {
        Badge badge;
        qint64 until = 0;
    };

    void send()
    {
        const auto now = QDateTime::currentMSecsSinceEpoch();
        if (this->busy_ || now < this->pausedUntil_)
        {
            return;
        }
        QStringList people;
        {
            std::unique_lock lock(this->mutex_);
            if (!(getSettings()->*this->setting))
            {
                this->queue_.clear();
                this->queued_.clear();
            }
            if (this->queue_.isEmpty())
            {
                this->timer_.stop();
                return;
            }
            people = this->queue_.mid(0, this->atOnce_);
            this->queue_.remove(0, people.size());
        }
        this->busy_ = true;
        this->ask_(people, this, [this, people](auto answer) {
            this->busy_ = false;
            const auto now = QDateTime::currentMSecsSinceEpoch();
            bool different = false;
            {
                std::unique_lock lock(this->mutex_);
                if (this->known_.size() > KNOWN_MAX)
                {
                    this->known_.removeIf([now](const auto &entry) {
                        return entry.value().until < now;
                    });
                }
                for (const auto &who : people)
                {
                    this->queued_.remove(who);
                    if (!answer)
                    {
                        continue;
                    }
                    auto &known = this->known_[who];
                    const auto badge = answer->value(who);
                    different = different || known.badge != badge;
                    known = {badge, now + GOOD_MS};
                }
            }
            if (!answer)
            {
                // Down, or asked too often: leave it alone for a while
                this->pausedUntil_ = now + PAUSE_MS;
            }
            if (different && this->changed)
            {
                this->changed();
            }
        });
    }

    int atOnce_;
    Ask ask_;
    QTimer timer_;
    bool busy_ = false;
    qint64 pausedUntil_ = 0;
    mutable std::shared_mutex mutex_;
    QHash<QString, Known> known_;
    QStringList queue_;
    QSet<QString> queued_;
};

/// cyex.tv: up to 100 people at once, answered with badge IDs from a catalog
void askCyexTv(const QStringList &ids, QObject *caller,
               ChatterLookup::Answer done)
{
    static QHash<QString, std::shared_ptr<const Emote>> catalog;
    const auto people = [ids, caller, done] {
        NetworkRequest(
            u"https://api.cyex.tv/v1/cosmetics/users?platform=twitch&ids="_s +
            ids.join(u','))
            .header("Accept", "application/json")
            .timeout(10000)
            .maximumResponseSize(1024 * 1024)
            .caller(caller)
            .onSuccess([done](const NetworkResult &result) {
                QHash<QString, std::shared_ptr<const Emote>> found;
                for (const auto &value : result.parseJson()["users"].toArray())
                {
                    const auto user = value.toObject();
                    if (const auto badge =
                            catalog.value(user["badge_id"].toString()))
                    {
                        found.insert(user["platform_user_id"].toString(),
                                     badge);
                    }
                }
                done(found);
            })
            .onError([done](const NetworkResult &) {
                done(std::nullopt);
            })
            .execute();
    };
    if (!catalog.isEmpty())
    {
        people();
        return;
    }
    NetworkRequest(u"https://api.cyex.tv/v1/cosmetics"_s)
        .header("Accept", "application/json")
        .timeout(15000)
        .maximumResponseSize(MAX_BYTES)
        .caller(caller)
        .onSuccess([people, done](const NetworkResult &result) {
            for (const auto &value : result.parseJson()["badges"].toArray())
            {
                const auto badge = value.toObject();
                QString picture;
                for (const auto &entry :
                     badge["image"].toObject()["files"].toArray())
                {
                    const auto file = entry.toObject();
                    if (file["name"].toString() == u"4x.webp"_s)
                    {
                        picture = file["url"].toString();
                    }
                }
                const auto id = badge["id"].toString();
                const auto name = badge["tooltip"].toString();
                if (auto made = makeBadge(
                        "cy", "https://cyex.tv", id,
                        withAppName("cyex", name.isEmpty()
                                                ? badge["name"].toString()
                                                : name),
                        picture))
                {
                    catalog.insert(id, std::move(made));
                }
            }
            if (catalog.isEmpty())
            {
                done(std::nullopt);
                return;
            }
            people();
        })
        .onError([done](const NetworkResult &) {
            done(std::nullopt);
        })
        .execute();
}

/// EloWard: someone's League of Legends rank, by login
void askEloWard(const QStringList &logins, QObject *caller,
                ChatterLookup::Answer done)
{
    const auto login = logins.value(0);
    NetworkRequest(
        u"https://eloward-ranks.unleashai.workers.dev/api/ranks/lol/"_s + login)
        .header("Accept", "application/json")
        .timeout(10000)
        .maximumResponseSize(64 * 1024)
        .caller(caller)
        .onSuccess([done, login](const NetworkResult &result) {
            const auto rank = result.parseJson();
            const auto tier = rank["rank_tier"].toString().toLower();
            static const QStringList tiers{
                u"iron"_s,     u"bronze"_s,  u"silver"_s,      u"gold"_s,
                u"platinum"_s, u"emerald"_s, u"diamond"_s,     u"master"_s,
                u"grandmaster"_s, u"challenger"_s, u"unranked"_s};
            QHash<QString, std::shared_ptr<const Emote>> found;
            if (tiers.contains(tier))
            {
                auto title = tier;
                title[0] = title[0].toUpper();
                const auto division = rank["rank_division"].toString();
                if (!division.isEmpty() && tiers.indexOf(tier) < 7)
                {
                    title += u' ' + division.left(4);
                }
                const auto points = rank["lp"].toInt();
                if (points > 0)
                {
                    title += u" (%1 LP)"_s.arg(points);
                }
                if (const auto badge = makeBadge(
                        "el", "https://eloward.com",
                        tier + u'-' + rank["rank_division"].toString() + u'-' +
                            QString::number(points),
                        u"League of Legends: "_s + title,
                        u"https://eloward-cdn.unleashai.workers.dev/lol/"_s +
                            tier + u".png"_s))
                {
                    found.insert(login, badge);
                }
            }
            done(found);
        })
        .onError([done](const NetworkResult &result) {
            // Not found is an answer: no account
            if (result.status().value_or(0) == 404)
            {
                done(QHash<QString, std::shared_ptr<const Emote>>{});
                return;
            }
            done(std::nullopt);
        })
        .execute();
}

ChatterLookup &cyexTv()
{
    static auto *lookup = new ChatterLookup(
        "cy", "cyex.tv", &Settings::showBadgesCyexTv, 100, 1500, askCyexTv);
    return *lookup;
}

ChatterLookup &eloWard()
{
    static auto *lookup = new ChatterLookup(
        "el", "EloWard", &Settings::showBadgesEloWard, 1, 1000, askEloWard);
    return *lookup;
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
        case App::ChatsenOld:
            return parseChatsenOld(json);
        case App::Satorino:
            return parseSatorino(json);
        case App::Moddex:
            return parseModdex(json);
        case App::PolandBot:
            return parsePolandBot(json);
        case App::Pears:
            return parsePears(json);
        case App::UChat:
            return parseUChat(json);
        case App::BChat:
            return parseBChat(json);
        case App::Enhancer:
            return parseEnhancer(json);
        case App::SevenOverlay:
            return parseSevenOverlay(json);
        case App::Folhinha:
            return parseFolhinha(json);
        case App::Turteg:
            return parseTurteg(json);
        case App::Betterino:
            return parseBetterino(json);
        case App::Twir:
            return parseTwir(json);
        case App::CyexDeck:
            return parseCyexDeck(json);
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
    for (auto *lookup : {&cyexTv(), &eloWard()})
    {
        lookup->changed = [this] {
            this->badgesUpdated.invoke();
        };
        (getSettings()->*lookup->setting)
            .connect(
                [this](bool, auto) {
                    this->badgesUpdated.invoke();
                },
                holder, false);
    }
}

void ForkBadges::reload()
{
    for (const auto &source : SOURCES)
    {
        this->request(source.app);
    }
    cyexTv().forget();
    eloWard().forget();
}

void ForkBadges::askRank(const QString &login)
{
    static const QRegularExpression valid(u"^[a-z0-9_]{1,25}$"_s);
    const auto name = login.toLower();
    if (valid.match(name).hasMatch())
    {
        eloWard().lookUp(name);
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
        // An app with two lists only shows one badge
        const auto key = QString::fromLatin1(source.key);
        if (!found.empty() && found.back().key == key)
        {
            continue;
        }
        if (auto badge = wearers.value(
                source.app == App::Chatty ? login.toLower() : userId))
        {
            found.push_back({key, badge});
        }
    }
    lock.unlock();
    if (getSettings()->showBadgesCyexTv)
    {
        static const QRegularExpression digits(u"^[0-9]{1,20}$"_s);
        if (digits.match(userId).hasMatch())
        {
            cyexTv().lookUp(userId);
        }
        if (auto badge = cyexTv().badgeOf(userId))
        {
            found.push_back({QString::fromLatin1(cyexTv().key), badge});
        }
    }
    if (getSettings()->showBadgesEloWard)
    {
        if (auto badge = eloWard().badgeOf(login.toLower()))
        {
            found.push_back({QString::fromLatin1(eloWard().key), badge});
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
    for (const auto *lookup : {&cyexTv(), &eloWard()})
    {
        if (emote.name.string.startsWith(QLatin1String(lookup->key) +
                                         u"-app:"_s))
        {
            return QString::fromLatin1(lookup->key);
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
    for (const auto *lookup : {&cyexTv(), &eloWard()})
    {
        if (key == QLatin1String(lookup->key))
        {
            return QString::fromLatin1(lookup->name);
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
    const auto failed = [app](const NetworkResult &result) {
        qCWarning(chatterinoApp)
            << "Loading badges failed for" << sourceOf(app).name << ":"
            << result.formatError();
    };
    const auto get = [this](const char *address) {
        return NetworkRequest(QString::fromLatin1(address))
            .header("Accept", "application/json")
            .timeout(20000)
            .maximumResponseSize(MAX_BYTES)
            .caller(this);
    };
    if (source.catalog == nullptr)
    {
        get(source.list)
            .onSuccess([this, app](const NetworkResult &result) {
                this->received(app, result.getData());
            })
            .onError(failed)
            .execute();
        return;
    }
    // The badges first, then who has them, handed on together
    get(source.catalog)
        .onSuccess([this, app, get, failed](const NetworkResult &catalog) {
            get(sourceOf(app).list)
                .onSuccess([this, app, badges = catalog.getData()](
                               const NetworkResult &list) {
                    this->received(app, R"({"catalog":)" + badges +
                                            R"(,"list":)" + list.getData() +
                                            '}');
                })
                .onError(failed)
                .execute();
        })
        .onError(failed)
        .execute();
}

void ForkBadges::received(App app, const QByteArray &data)
{
    const auto at = static_cast<size_t>(app);
    if (data == this->lastPayloads_[at])
    {
        return;
    }
    auto wearers = parse(app, data);
    if (!wearers)
    {
        qCWarning(chatterinoApp)
            << "Ignoring an invalid badge list of" << sourceOf(app).name;
        return;
    }
    this->lastPayloads_[at] = data;
    qCDebug(chatterinoApp) << "Loaded badges of" << sourceOf(app).name << "for"
                           << wearers->size() << "people";
    {
        std::unique_lock lock(this->mutex_);
        this->wearers_[at] = std::move(*wearers);
    }
    this->badgesUpdated.invoke();
}

}  // namespace chatterino
