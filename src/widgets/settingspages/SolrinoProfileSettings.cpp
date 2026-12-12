#include "widgets/settingspages/SolrinoProfileSettings.hpp"

#include "Application.hpp"
#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "singletons/Settings.hpp"

#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QPointer>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace chatterino {

namespace {

constexpr auto SEVENTV_API = "https://api.7tv.app/v4";
/// 7TV refuses anything bigger
constexpr qint64 MAX_PICTURE_BYTES = 7 * 1024 * 1024;

struct SevenTvLogin {
    QString token;
    QString userId;
    QString login;
};

/// The 7TV sign-in from the Vanity menu, if it belongs to the Twitch account
/// in use now
SevenTvLogin sevenTvLogin()
{
    auto *settings = getSettings();
    const auto owner = settings->sevenTVVanityTwitchUserId.getValue().trimmed();
    const auto current =
        getApp()->getAccounts()->twitch.getCurrent()->getUserId();
    if (!owner.isEmpty() && owner != current)
    {
        return {};
    }
    auto token = settings->sevenTVVanityToken.getValue().trimmed();
    while (token.startsWith(QStringLiteral("Bearer "), Qt::CaseInsensitive))
    {
        token = token.mid(7).trimmed();
    }
    return {token, settings->sevenTVVanityUserId.getValue().trimmed(),
            settings->sevenTVVanityLogin.getValue().trimmed()};
}

/// 7TV's own words for why something didn't work
QString errorText(const NetworkResult &result)
{
    const auto json = result.parseJson();
    auto message = json.value(QStringLiteral("error")).toString();
    if (message.isEmpty())
    {
        message = json.value(QStringLiteral("errors"))
                      .toArray()
                      .first()
                      .toObject()
                      .value(QStringLiteral("message"))
                      .toString();
    }
    if (message.contains(QStringLiteral("cannot set custom profile picture"),
                         Qt::CaseInsensitive))
    {
        return QStringLiteral("7TV only lets 7TV subscribers use their own "
                              "profile picture.");
    }
    if (message.contains(QStringLiteral("already pending"),
                         Qt::CaseInsensitive))
    {
        return QStringLiteral("7TV is still processing your last picture. "
                              "Try again in a minute.");
    }
    return message.isEmpty() ? result.formatError() : message;
}

}  // namespace

QWidget *makeSolrinoProfileSettings(QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);

    // ------------------------------------------------------------ 7TV
    auto *sevenTvTitle = new QLabel(QStringLiteral("<b>7TV profile picture</b>"), box);
    layout->addWidget(sevenTvTitle);
    auto *status = new QLabel(box);
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    layout->addWidget(status);

    auto *row = new QHBoxLayout();
    auto *choose = new QPushButton(QStringLiteral("Choose a picture..."), box);
    auto *remove = new QPushButton(QStringLiteral("Remove picture"), box);
    choose->setToolTip(QStringLiteral(
        "PNG, JPG, GIF, WebP or AVIF, up to 7 MB. GIFs and WebP can move. "
        "7TV checks it before it shows."));
    row->addWidget(choose);
    row->addWidget(remove);
    row->addStretch(1);
    layout->addLayout(row);

    const QPointer<QLabel> statusRef(status);
    const auto setStatus = [statusRef](const QString &text) {
        if (statusRef)
        {
            statusRef->setText(text);
        }
    };
    const auto showSignedIn = [setStatus, choose, remove] {
        const auto login = sevenTvLogin();
        const bool ready = !login.token.isEmpty() && !login.userId.isEmpty();
        choose->setEnabled(ready);
        remove->setEnabled(ready);
        setStatus(ready ? QStringLiteral("Signed in to 7TV%1. 7TV only lets "
                                         "7TV subscribers use their own "
                                         "picture.")
                              .arg(login.login.isEmpty()
                                       ? QString()
                                       : QStringLiteral(" as ") + login.login)
                        : QStringLiteral("Sign in to 7TV first: type /vanity "
                                         "in any chat and connect 7TV there."));
    };
    showSignedIn();

    QObject::connect(choose, &QPushButton::clicked, box, [box, setStatus,
                                                          choose, showSignedIn] {
        const auto login = sevenTvLogin();
        if (login.token.isEmpty() || login.userId.isEmpty())
        {
            showSignedIn();
            return;
        }
        const auto path = QFileDialog::getOpenFileName(
            box, QStringLiteral("Choose your 7TV profile picture"), {},
            QStringLiteral("Pictures (*.png *.jpg *.jpeg *.gif *.webp *.avif)"));
        if (path.isEmpty())
        {
            return;
        }
        QFile file(path);
        if (QFileInfo(path).size() > MAX_PICTURE_BYTES)
        {
            setStatus(QStringLiteral("That picture is over 7 MB. Pick a "
                                     "smaller one."));
            return;
        }
        if (!file.open(QIODevice::ReadOnly))
        {
            setStatus(QStringLiteral("Couldn't open that file."));
            return;
        }
        const auto bytes = file.readAll();
        const auto mime = QMimeDatabase().mimeTypeForData(bytes).name();
        if (!mime.startsWith(QStringLiteral("image/")))
        {
            setStatus(QStringLiteral("That file isn't a picture."));
            return;
        }

        choose->setEnabled(false);
        setStatus(QStringLiteral("Uploading..."));
        NetworkRequest(QString::fromLatin1(SEVENTV_API) +
                           QStringLiteral("/users/%1/profile-picture")
                               .arg(login.userId),
                       NetworkRequestType::Post)
            .header("Authorization",
                    (QStringLiteral("Bearer ") + login.token).toUtf8())
            .header("Content-Type", mime.toUtf8())
            .payload(bytes)
            .timeout(60000)
            .caller(box)
            .onSuccess([setStatus](const NetworkResult &) {
                setStatus(QStringLiteral(
                    "Uploaded. 7TV checks new pictures first, so it can take "
                    "a few minutes to show everywhere."));
            })
            .onError([setStatus](const NetworkResult &result) {
                setStatus(QStringLiteral("That didn't work: ") +
                          errorText(result));
            })
            .finally([choose] {
                choose->setEnabled(true);
            })
            .execute();
    });

    QObject::connect(remove, &QPushButton::clicked, box, [box, setStatus,
                                                          showSignedIn] {
        const auto login = sevenTvLogin();
        if (login.token.isEmpty() || login.userId.isEmpty())
        {
            showSignedIn();
            return;
        }
        if (QMessageBox::question(
                box, QStringLiteral("Remove 7TV picture"),
                QStringLiteral("Remove your 7TV profile picture? Your Twitch "
                               "picture shows instead.")) != QMessageBox::Yes)
        {
            return;
        }
        setStatus(QStringLiteral("Removing..."));
        const QJsonObject body{
            {QStringLiteral("query"),
             QStringLiteral("mutation RemoveProfilePicture($userId: Id!) { "
                            "users { user(id: $userId) { removeProfilePicture "
                            "{ id } } } }")},
            {QStringLiteral("variables"),
             QJsonObject{{QStringLiteral("userId"), login.userId}}},
        };
        NetworkRequest(QString::fromLatin1(SEVENTV_API) + QStringLiteral("/gql"),
                       NetworkRequestType::Post)
            .header("Authorization",
                    (QStringLiteral("Bearer ") + login.token).toUtf8())
            .json(body)
            .timeout(20000)
            .caller(box)
            .onSuccess([setStatus](const NetworkResult &result) {
                const auto errors = result.parseJson()
                                        .value(QStringLiteral("errors"))
                                        .toArray();
                setStatus(errors.isEmpty()
                              ? QStringLiteral("Removed your 7TV picture.")
                              : QStringLiteral("That didn't work: ") +
                                    errors.first()
                                        .toObject()
                                        .value(QStringLiteral("message"))
                                        .toString());
            })
            .onError([setStatus](const NetworkResult &result) {
                setStatus(QStringLiteral("That didn't work: ") +
                          errorText(result));
            })
            .execute();
    });

    // ------------------------------------------------------------ Twitch
    layout->addSpacing(8);
    layout->addWidget(new QLabel(QStringLiteral("<b>Twitch profile</b>"), box));
    auto *twitchNote = new QLabel(
        QStringLiteral("Twitch doesn't let apps change your profile picture, "
                       "banner, display name or bio, so this opens Twitch's "
                       "own profile settings in your browser. Your name color "
                       "can be changed in chat with /color."),
        box);
    twitchNote->setWordWrap(true);
    layout->addWidget(twitchNote);
    auto *twitchRow = new QHBoxLayout();
    auto *openTwitch =
        new QPushButton(QStringLiteral("Open Twitch profile settings"), box);
    twitchRow->addWidget(openTwitch);
    twitchRow->addStretch(1);
    layout->addLayout(twitchRow);
    QObject::connect(openTwitch, &QPushButton::clicked, box, [] {
        QDesktopServices::openUrl(
            QUrl(QStringLiteral("https://www.twitch.tv/settings/profile")));
    });

    return box;
}

}  // namespace chatterino
