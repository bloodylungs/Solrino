#pragma once

#include <QHash>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <shared_mutex>
#include <vector>

namespace chatterino {

struct Emote;

/// Reads Moltorino's own badge list, only to show people's Moltorino badges with
/// Moltorino's artwork next to any Solrino badge they have. Nothing is sent to
/// Moltorino unless you pick one of your own Moltorino badges to wear.
class MoltorinoOriginalBadges final : public QObject
{
public:
    static MoltorinoOriginalBadges &instance();

    void start();
    /// Asks for the list again now, for "Reload badges and paints"
    void reload()
    {
        this->request();
    }

    struct OwnedBadge {
        QString id;
        std::shared_ptr<const Emote> emote;
        /// The one Moltorino shows next to their name
        bool active = false;
    };

    /// The badge this person shows on Moltorino, or nullptr.
    std::shared_ptr<const Emote> getBadge(const QString &userId) const;

    /// Every Moltorino badge this person has, the shown one first.
    std::vector<OwnedBadge> getOwnedBadges(const QString &userId) const;

    /// Wears one of your Moltorino badges, or none with an empty ID. Calls
    /// `done` with why it didn't work, or an empty string if it did.
    void wear(const QString &userId, const QString &badgeId,
              std::function<void(const QString &error)> done);

private:
    void request();
    bool apply(const QByteArray &payload);

    mutable std::shared_mutex mutex_;
    QHash<QString, std::shared_ptr<const Emote>> users_;
    QHash<QString, std::vector<OwnedBadge>> owned_;
};

}  // namespace chatterino
