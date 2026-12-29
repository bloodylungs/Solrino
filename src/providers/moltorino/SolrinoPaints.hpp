#pragma once

#include "providers/seventv/paints/Paint.hpp"

#include <QImage>
#include <QJsonObject>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>
#include <shared_mutex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace chatterino {

/// A username paint made by Solrino. Colors come from a function of where
/// along the name (0 to 1) and, for animated paints, how many seconds have
/// passed, so animated paints move on their own as chats repaint.
class SolrinoPaint final : public Paint
{
public:
    using ColorAt = std::function<QColor(qreal position, qreal seconds)>;

    struct Style {
        QString id;
        QString name;
        QString description;
        bool animated = false;
        /// Degrees, 0 runs left to right, 90 runs top to bottom
        qreal angle = 0;
        /// For animated paints, how many names the pattern spans before it
        /// repeats. 1 fits the pattern to the name.
        qreal repeatLength = 1;
        ColorAt color;
        /// Sharp-edged stops for striped paints; used instead of `color`
        QGradientStops stripes;
        /// Stripe width relative to the text height
        qreal stripeWidth = 0;
        std::vector<PaintDropShadow> shadows;
        /// For animated striped paints, how many stripes slide past a second
        qreal stripeSpeed = 0;
        /// For animated paints, how many degrees the pattern turns a second
        qreal spin = 0;
        /// Colors spread out from the middle of the name instead of across it.
        /// `color` gets 0 at the center and 1 at the edges.
        bool radial = false;
        /// A picture stretched over the name, used instead of `color`. This is
        /// its resource path, and the website uses the same file name.
        QString image;
        /// Fill the name and cut off what sticks out, instead of stretching the
        /// picture. A pattern keeps its shape on long names this way.
        bool fillName = false;
        /// Made for one person: their Twitch user ID. The badge server
        /// checks it. Empty for paints everyone can wear.
        QString onlyFor;

        bool canBeWornBy(const QString &userId) const;
    };

    explicit SolrinoPaint(Style style);

    QBrush asBrush(QColor userColor, QRectF drawingRect) const override;
    const std::vector<PaintDropShadow> &getDropShadows() const override;
    bool animated() const override;

    const Style &style() const;

protected:
    qint64 sourcePixmapCacheKey() const override;
    qreal extraLetterWidth() const override;

private:
    /// The picture to show now, for paints made from one
    const QImage *currentFrame() const;

    Style style_;
    /// Frames and when each one ends, read the first time they're needed
    mutable std::vector<std::pair<QImage, qint64>> frames_;
    mutable bool framesRead_ = false;
};

/// Every paint's settings and sampled colors as JSON, for the website's
/// paint try-on. Animated paints are sampled over a few seconds.
QByteArray exportSolrinoPaintsJson();

class SolrinoPaints
{
public:
    static constexpr auto ID_PREFIX = "solrino:";
    /// Worn like a paint by people who'd rather show their JilTV paint
    static constexpr auto SHOW_JILTV = "show_jiltv";

    static SolrinoPaints &instance();

    /// Every paint Solrino offers, in the order shown in Vanity
    const std::vector<std::shared_ptr<SolrinoPaint>> &catalog() const;

    /// Accepts a bare paint id or one starting with "solrino:"
    std::shared_ptr<SolrinoPaint> byId(QStringView id) const;

    /// The paint someone is wearing, by Twitch login
    std::shared_ptr<SolrinoPaint> forLogin(const QString &login) const;

    /// Whether this person shows their JilTV paint before their 7TV one
    bool prefersJilTV(const QString &login) const;

    /// The paint this person chose on this device, or empty for none
    QString ownPaint(const QString &login) const;

    /// The Solrino paint this person picked, also while they show their 7TV
    /// or JilTV paint instead. Null if they have none.
    std::shared_ptr<SolrinoPaint> pickedPaint(const QString &login) const;

    /// Keeps the picked paint of an account on this device
    void setPickedPaint(const QString &login, const QString &paintId);

    /// Wears a paint (or none, when `paintId` is empty) on this device right
    /// away, and saves it to the Solrino server so other people see it.
    /// `done` gets whether the server confirmed it.
    void setOwnPaint(const QString &login, const QString &userId,
                     const QString &oauthToken, const QString &paintId,
                     QObject *caller, std::function<void(bool)> done);

    /// Reads everyone's paints from the Solrino badge list
    void applyServerUsers(const QJsonObject &users);

private:
    SolrinoPaints();
    void loadOwnPaints();
    void saveOwnPaints() const;
    /// Call with the lock held after either map changes
    void refreshAnyWorn();

    std::vector<std::shared_ptr<SolrinoPaint>> catalog_;
    std::unordered_map<QString, std::shared_ptr<SolrinoPaint>> byId_;
    /// Lets chats skip the lookup entirely while nobody wears a paint
    std::atomic<bool> anyWorn_{false};
    mutable std::shared_mutex mutex_;
    std::unordered_map<QString, QString> serverPaints_;
    std::unordered_map<QString, QString> serverPicked_;
    std::unordered_map<QString, QString> ownPaints_;
};

}  // namespace chatterino
