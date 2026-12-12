#pragma once

#include "providers/twitch/api/TwitchGql.hpp"

#include <QDialog>
#include <QMap>
#include <QString>
#include <QStringList>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;

namespace chatterino {

/// Which Twitch badges "Random Twitch badge on every message" picks from.
///
/// Each list holds "set/version" keys. An empty list means every badge you
/// have, including ones you get later.
struct BadgeRotation {
    /// Your global badges, used in every chat not listed in `channels`
    QStringList global;
    /// Chats that rotate their own badges (subscriber and so on) instead
    QMap<QString, QStringList> channels;

    static BadgeRotation load();
    void save() const;

    static QString keyOf(const GqlVanityBadge &badge);
    /// The badges of `owned` that `picks` allows
    static QVector<GqlVanityBadge> allowed(const QVector<GqlVanityBadge> &owned,
                                           const QStringList &picks);
};

/// Chooses the badges to rotate through, everywhere and per channel
class BadgeRotationDialog final : public QDialog
{
public:
    static void showDialog(const QString &currentChannel, QWidget *parent);

private:
    BadgeRotationDialog(QString currentChannel, QWidget *parent);

    QString selectedChannel() const;
    void refillPlaces(const QString &select);
    void loadBadges();
    void showBadges(const QVector<GqlVanityBadge> &badges);
    void savePicks();
    void addChannel();
    void removeChannel();

    QString currentChannel_;
    BadgeRotation rotation_;
    /// Counts loads, so a slow answer for another place is ignored
    int load_ = 0;
    bool filling_ = false;

    QComboBox *place_;
    QPushButton *remove_;
    QLabel *status_;
    QListWidget *list_;
};

}  // namespace chatterino
