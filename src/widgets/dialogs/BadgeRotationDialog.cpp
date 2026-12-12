#include "widgets/dialogs/BadgeRotationDialog.hpp"

#include "Application.hpp"
#include "common/Channel.hpp"
#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "providers/moltorino/MoltorinoAuth.hpp"
#include "providers/twitch/api/Helix.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "singletons/Fonts.hpp"
#include "singletons/Settings.hpp"
#include "widgets/dialogs/MoltorinoDialogTheme.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

#include <utility>

namespace chatterino {

namespace {

/// Stands for "none of them", since an empty list means all
const QString NONE = QStringLiteral("-");

QStringList stringsOf(const QJsonValue &value)
{
    QStringList list;
    for (const auto &item : value.toArray())
    {
        const auto text = item.toString();
        if (!text.isEmpty() && list.size() < 1000)
        {
            list.append(text);
        }
    }
    return list;
}

}  // namespace

BadgeRotation BadgeRotation::load()
{
    const auto root =
        QJsonDocument::fromJson(
            getSettings()->solrinoBadgeRotation.getValue().toUtf8())
            .object();
    BadgeRotation rotation;
    rotation.global = stringsOf(root.value("global"));
    const auto channels = root.value("channels").toObject();
    for (auto it = channels.begin(); it != channels.end(); ++it)
    {
        rotation.channels.insert(it.key().toLower(), stringsOf(it.value()));
    }
    return rotation;
}

void BadgeRotation::save() const
{
    QJsonObject perChannel;
    for (auto it = this->channels.begin(); it != this->channels.end(); ++it)
    {
        perChannel.insert(it.key(), QJsonArray::fromStringList(it.value()));
    }
    const QJsonObject root{
        {"global", QJsonArray::fromStringList(this->global)},
        {"channels", perChannel},
    };
    getSettings()->solrinoBadgeRotation = QString::fromUtf8(
        QJsonDocument(root).toJson(QJsonDocument::Compact));
    getSettings()->requestSave();
}

QString BadgeRotation::keyOf(const GqlVanityBadge &badge)
{
    return badge.setId + u'/' + badge.version;
}

QVector<GqlVanityBadge> BadgeRotation::allowed(
    const QVector<GqlVanityBadge> &owned, const QStringList &picks)
{
    if (picks.isEmpty())
    {
        return owned;
    }
    QVector<GqlVanityBadge> badges;
    for (const auto &badge : owned)
    {
        if (picks.contains(keyOf(badge)))
        {
            badges.append(badge);
        }
    }
    return badges;
}

void BadgeRotationDialog::showDialog(const QString &currentChannel,
                                     QWidget *parent)
{
    static QPointer<BadgeRotationDialog> open;
    if (open == nullptr)
    {
        open = new BadgeRotationDialog(currentChannel, parent);
    }
    open->show();
    open->raise();
    open->activateWindow();
}

BadgeRotationDialog::BadgeRotationDialog(QString currentChannel,
                                         QWidget *parent)
    : QDialog(parent)
    , currentChannel_(std::move(currentChannel).trimmed().toLower())
    , rotation_(BadgeRotation::load())
{
    this->setWindowTitle(QStringLiteral("Badge rotation"));
    this->setAttribute(Qt::WA_DeleteOnClose);
    this->setFont(getApp()->getFonts()->getFont(FontStyle::UiMedium, 1.F));
    this->resize(430, 520);

    auto *root = new QVBoxLayout(this);
    root->setSpacing(9);

    auto *enabled = new QCheckBox(
        QStringLiteral("Wear a different badge on every message"), this);
    enabled->setChecked(getSettings()->solrinoRandomBadgeEveryMessage);
    QObject::connect(enabled, &QCheckBox::toggled, this, [](bool on) {
        getSettings()->solrinoRandomBadgeEveryMessage = on;
    });
    root->addWidget(enabled);

    auto *hint = new QLabel(
        QStringLiteral("Every chat rotates your global badges. Add a channel "
                       "to rotate its own badges there instead, like your "
                       "subscriber badges."),
        this);
    hint->setObjectName(QStringLiteral("SecondaryText"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto *places = new QHBoxLayout;
    this->place_ = new QComboBox(this);
    places->addWidget(this->place_, 1);
    auto *add = new QPushButton(QStringLiteral("Add channel..."), this);
    add->setAutoDefault(false);
    QObject::connect(add, &QPushButton::clicked, this, [this] {
        this->addChannel();
    });
    places->addWidget(add);
    this->remove_ = new QPushButton(QStringLiteral("Remove"), this);
    this->remove_->setAutoDefault(false);
    QObject::connect(this->remove_, &QPushButton::clicked, this, [this] {
        this->removeChannel();
    });
    places->addWidget(this->remove_);
    root->addLayout(places);

    this->status_ = new QLabel(this);
    this->status_->setWordWrap(true);
    root->addWidget(this->status_);

    this->list_ = new QListWidget(this);
    this->list_->setIconSize({20, 20});
    this->list_->setSelectionMode(QAbstractItemView::NoSelection);
    QObject::connect(this->list_, &QListWidget::itemChanged, this, [this] {
        this->savePicks();
    });
    root->addWidget(this->list_, 1);

    auto *buttons = new QHBoxLayout;
    const auto setAll = [this](Qt::CheckState state) {
        this->filling_ = true;
        for (int i = 0; i < this->list_->count(); ++i)
        {
            this->list_->item(i)->setCheckState(state);
        }
        this->filling_ = false;
        this->savePicks();
    };
    auto *all = new QPushButton(QStringLiteral("All"), this);
    all->setAutoDefault(false);
    QObject::connect(all, &QPushButton::clicked, this, [setAll] {
        setAll(Qt::Checked);
    });
    buttons->addWidget(all);
    auto *none = new QPushButton(QStringLiteral("None"), this);
    none->setAutoDefault(false);
    QObject::connect(none, &QPushButton::clicked, this, [setAll] {
        setAll(Qt::Unchecked);
    });
    buttons->addWidget(none);
    buttons->addStretch(1);
    auto *done = new QPushButton(QStringLiteral("Done"), this);
    QObject::connect(done, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(done);
    root->addLayout(buttons);

    this->setStyleSheet(moltorinoDialogStyleSheet());
    installMoltorinoDialogTheme(this);

    this->refillPlaces(this->rotation_.channels.contains(this->currentChannel_)
                           ? this->currentChannel_
                           : QString());
    QObject::connect(this->place_, &QComboBox::currentIndexChanged, this,
                     [this] {
                         if (!this->filling_)
                         {
                             this->loadBadges();
                         }
                     });
    this->loadBadges();
}

QString BadgeRotationDialog::selectedChannel() const
{
    return this->place_->currentData().toString();
}

void BadgeRotationDialog::refillPlaces(const QString &select)
{
    this->filling_ = true;
    this->place_->clear();
    this->place_->addItem(QStringLiteral("Every chat (global badges)"),
                          QString());
    for (auto it = this->rotation_.channels.begin();
         it != this->rotation_.channels.end(); ++it)
    {
        this->place_->addItem(QStringLiteral("#%1 (channel badges)")
                                  .arg(it.key()),
                              it.key());
    }
    this->place_->setCurrentIndex(
        std::max(0, this->place_->findData(select)));
    this->filling_ = false;
}

void BadgeRotationDialog::loadBadges()
{
    const int load = ++this->load_;
    const auto channel = this->selectedChannel();
    this->remove_->setEnabled(!channel.isEmpty());
    this->filling_ = true;
    this->list_->clear();
    this->filling_ = false;
    this->status_->setText(QStringLiteral("Loading your badges..."));
    this->status_->show();

    const auto account = getApp()->getAccounts()->twitch.getCurrent();
    const auto token = MoltorinoAuth::resolveSelectedUserToken();
    if (account->isAnon() || !token.hasToken())
    {
        this->status_->setText(QStringLiteral("Log in to Twitch first."));
        return;
    }
    const TwitchGqlAuth auth{token.token, token.clientId};
    QPointer<BadgeRotationDialog> self(this);
    const auto failed = [self, load](const QString &message) {
        if (self && self->load_ == load)
        {
            self->status_->setText(
                QStringLiteral("Couldn't load your badges: ") + message);
        }
    };
    const auto ask = [self, load, auth, failed,
                      global = channel.isEmpty()](const QString &login,
                                                  const QString &id) {
        TwitchGql::getVanityState(
            login, id, auth,
            [self, load, global](const GqlVanityState &state) {
                if (self && self->load_ == load)
                {
                    self->showBadges(global ? state.globalBadges
                                            : state.channelBadges);
                }
            },
            failed);
    };
    if (channel.isEmpty())
    {
        // Global badges are the same everywhere, so ask with your own chat
        ask(account->getUserName(), account->getUserId());
        return;
    }
    getHelix()->getUserByName(
        channel,
        [ask](const HelixUser &user) {
            ask(user.login, user.id);
        },
        [failed] {
            failed(QStringLiteral("that channel wasn't found."));
        });
}

void BadgeRotationDialog::showBadges(const QVector<GqlVanityBadge> &badges)
{
    const auto channel = this->selectedChannel();
    const auto picks = channel.isEmpty() ? this->rotation_.global
                                         : this->rotation_.channels[channel];
    this->status_->setText(
        channel.isEmpty()
            ? QStringLiteral("You have no global Twitch badges.")
            : QStringLiteral("You have no badges in #%1.").arg(channel));
    this->status_->setVisible(badges.isEmpty());

    this->filling_ = true;
    for (const auto &badge : badges)
    {
        const auto key = BadgeRotation::keyOf(badge);
        auto *item = new QListWidgetItem(
            badge.title.isEmpty() ? badge.setId : badge.title, this->list_);
        item->setData(Qt::UserRole, key);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(picks.isEmpty() || picks.contains(key)
                                ? Qt::Checked
                                : Qt::Unchecked);
        const auto picture =
            badge.image2.isEmpty() ? badge.image1 : badge.image2;
        if (picture.isEmpty())
        {
            continue;
        }
        NetworkRequest(QUrl(picture))
            .cache()
            .caller(this)
            .onSuccess([this, key, load = this->load_](
                           const NetworkResult &result) {
                QPixmap pixmap;
                if (load != this->load_ ||
                    !pixmap.loadFromData(result.getData()))
                {
                    return;
                }
                this->filling_ = true;
                for (int i = 0; i < this->list_->count(); ++i)
                {
                    if (this->list_->item(i)->data(Qt::UserRole) == key)
                    {
                        this->list_->item(i)->setIcon(QIcon(pixmap));
                    }
                }
                this->filling_ = false;
            })
            .execute();
    }
    this->filling_ = false;
}

void BadgeRotationDialog::savePicks()
{
    if (this->filling_ || this->list_->count() == 0)
    {
        return;
    }
    QStringList picks;
    for (int i = 0; i < this->list_->count(); ++i)
    {
        if (this->list_->item(i)->checkState() == Qt::Checked)
        {
            picks.append(this->list_->item(i)->data(Qt::UserRole).toString());
        }
    }
    if (picks.size() == this->list_->count())
    {
        // All of them, also the ones you get later
        picks.clear();
    }
    else if (picks.isEmpty())
    {
        picks = {NONE};
    }
    const auto channel = this->selectedChannel();
    if (channel.isEmpty())
    {
        this->rotation_.global = picks;
    }
    else
    {
        this->rotation_.channels[channel] = picks;
    }
    this->rotation_.save();
}

void BadgeRotationDialog::addChannel()
{
    bool ok = false;
    auto name = QInputDialog::getText(
                    this, QStringLiteral("Add channel"),
                    QStringLiteral("Rotate this channel's own badges in:"),
                    QLineEdit::Normal,
                    this->rotation_.channels.contains(this->currentChannel_)
                        ? QString()
                        : this->currentChannel_,
                    &ok)
                    .trimmed()
                    .toLower();
    if (name.startsWith(u'#') || name.startsWith(u'@'))
    {
        name.remove(0, 1);
    }
    static const QRegularExpression valid(
        QStringLiteral("^[a-z0-9_]{1,25}$"));
    if (!ok || !valid.match(name).hasMatch())
    {
        return;
    }
    if (!this->rotation_.channels.contains(name))
    {
        this->rotation_.channels.insert(name, {});
        this->rotation_.save();
    }
    this->refillPlaces(name);
    this->loadBadges();
}

void BadgeRotationDialog::removeChannel()
{
    const auto channel = this->selectedChannel();
    if (channel.isEmpty())
    {
        return;
    }
    this->rotation_.channels.remove(channel);
    this->rotation_.save();
    this->refillPlaces({});
    this->loadBadges();
}

}  // namespace chatterino
