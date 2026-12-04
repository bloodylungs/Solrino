#include "widgets/dialogs/SolrinoAnnouncement.hpp"

#include "Application.hpp"
#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "common/SolrinoVersion.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"
#include "util/PostToThread.hpp"
#include "widgets/helper/SolrinoTransitions.hpp"
#include "widgets/Window.hpp"

#include <QBoxLayout>
#include <QDateTime>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>
#include <QRadialGradient>
#include <QTimer>

#include <algorithm>

namespace chatterino::solrino {

namespace {

/// Someone who opens Solrino after this long has missed it
constexpr qint64 SHOW_FOR_SECONDS = 3 * 24 * 60 * 60;
constexpr int CLOSE_SIZE = 28;
constexpr int MAX_LINES = 4;
/// Space around the card
constexpr int GAP = 8;
/// Space inside the card, above and below the text
constexpr int PAD = 11;
constexpr int LOGO_SIZE = 38;
constexpr int TEXT_LEFT = GAP + 18 + LOGO_SIZE + 14;
constexpr int HEADER_HEIGHT = 18;
constexpr int HEADER_GAP = 4;
constexpr double MESSAGE_PIXELS = 14;

QPointer<AnnouncementBanner> shownBanner;

QFont bannerFont(double pixels, bool strong)
{
    QFont font(strong ? QStringLiteral("Segoe UI Semibold")
                      : QStringLiteral("Segoe UI"));
    font.setPixelSize(int(pixels));
    return font;
}

void showBanner(const QString &id, const QString &message, int attempt)
{
    auto *app = tryGetApp();
    if (app == nullptr || isAppAboutToQuit())
    {
        return;
    }
    auto *container = app->getWindows() != nullptr
                          ? app->getWindows()->getMainWindow().getLayoutContainer()
                          : nullptr;
    auto *layout =
        container != nullptr ? qobject_cast<QBoxLayout *>(container->layout())
                             : nullptr;
    if (layout == nullptr)
    {
        // Solrino is still starting up; try again in a moment
        if (attempt < 20)
        {
            QTimer::singleShot(3000, qApp, [id, message, attempt] {
                showBanner(id, message, attempt + 1);
            });
        }
        return;
    }

    // Counted as soon as it shows, so it never appears twice
    getSettings()->solrinoAnnouncementSeen = id;
    getSettings()->requestSave();

    if (shownBanner)
    {
        shownBanner->deleteLater();
    }
    shownBanner = new AnnouncementBanner(message, container);
    layout->setSpacing(0);
    layout->insertWidget(0, shownBanner);
    shownBanner->show();
    fadeChange(container);
}

}  // namespace

void receiveAnnouncement(const QJsonObject &announcement)
{
    const auto id = announcement.value("id").toString().trimmed();
    const auto message = announcement.value("message").toString().trimmed();
    const auto at = QDateTime::fromString(announcement.value("at").toString(),
                                          Qt::ISODate);
    if (id.isEmpty() || message.isEmpty() || !at.isValid())
    {
        return;
    }
    postToThread([id, message, at] {
        if (getSettings()->solrinoAnnouncementSeen.getValue() == id)
        {
            return;
        }
        if (at.secsTo(QDateTime::currentDateTimeUtc()) > SHOW_FOR_SECONDS)
        {
            return;
        }
        showBanner(id, message.left(300), 0);
    });
}

// ------------------------------------------------------------------ Banner

AnnouncementBanner::AnnouncementBanner(const QString &message, QWidget *parent)
    : QWidget(parent)
    , message_(message)
{
    this->setMouseTracking(true);
    this->setToolTip(message);
    this->relayout();
}

QRectF AnnouncementBanner::messageRect() const
{
    const double right = this->width() - GAP - 12 - CLOSE_SIZE - 12;
    const double top = GAP + PAD + HEADER_HEIGHT + HEADER_GAP;
    return {double(TEXT_LEFT), top, std::max(40.0, right - TEXT_LEFT),
            std::max(1.0, this->height() - top - GAP - PAD)};
}

void AnnouncementBanner::relayout()
{
    // As tall as the message needs, up to a few lines
    const QFontMetricsF metrics(bannerFont(MESSAGE_PIXELS, false));
    const auto bounds =
        metrics.boundingRect(QRectF(0, 0, this->messageRect().width(), 10000),
                             Qt::TextWordWrap, this->message_);
    const double lines =
        std::clamp(std::ceil(bounds.height() / metrics.lineSpacing()), 1.0,
                   double(MAX_LINES));
    const int height =
        int(std::ceil((2 * (GAP + PAD)) + HEADER_HEIGHT + HEADER_GAP +
                      (lines * metrics.lineSpacing())));
    if (this->height() != height)
    {
        this->setFixedHeight(height);
    }
    this->close_ = QRectF(this->width() - GAP - 12 - CLOSE_SIZE,
                          (height - CLOSE_SIZE) / 2.0, CLOSE_SIZE, CLOSE_SIZE);
}

void AnnouncementBanner::resizeEvent(QResizeEvent * /*event*/)
{
    this->relayout();
}

void AnnouncementBanner::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto card = QRectF(this->rect())
                          .adjusted(GAP + 0.5, GAP + 0.5, -GAP - 0.5,
                                    -GAP - 0.5);
    constexpr double RADIUS = 11;

    // A soft shadow under the card
    p.setPen(Qt::NoPen);
    for (int i = 4; i > 0; --i)
    {
        p.setBrush(QColor(0, 0, 0, 22));
        p.drawRoundedRect(card.adjusted(-i, -i + 2, i, i + 2), RADIUS + i,
                          RADIUS + i);
    }

    QPainterPath shape;
    shape.addRoundedRect(card, RADIUS, RADIUS);
    p.save();
    p.setClipPath(shape);
    p.fillRect(card, QColor(26, 17, 19));

    // Red light coming from behind the logo
    const QPointF logoCenter(GAP + 18 + (LOGO_SIZE / 2.0), card.center().y());
    QRadialGradient glow(logoCenter, 300);
    glow.setColorAt(0, QColor(227, 16, 28, 120));
    glow.setColorAt(0.45, QColor(190, 16, 34, 45));
    glow.setColorAt(1, QColor(190, 16, 34, 0));
    p.fillRect(card, glow);

    QLinearGradient edge(card.topLeft(), card.bottomLeft());
    edge.setColorAt(0, QColor(255, 92, 92));
    edge.setColorAt(1, QColor(190, 12, 28));
    p.fillRect(QRectF(card.left(), card.top(), 4, card.height()), edge);
    p.restore();

    QLinearGradient border(card.topLeft(), card.topRight());
    border.setColorAt(0, QColor(255, 80, 86, 170));
    border.setColorAt(1, QColor(255, 255, 255, 34));
    p.setPen(QPen(QBrush(border), 1));
    p.setBrush(Qt::NoBrush);
    p.drawPath(shape);

    // Solrino's logo in a circle
    const QRectF logoRect(logoCenter.x() - (LOGO_SIZE / 2.0),
                          logoCenter.y() - (LOGO_SIZE / 2.0), LOGO_SIZE,
                          LOGO_SIZE);
    p.setPen(QPen(QColor(255, 96, 100, 150), 1.4));
    p.setBrush(QColor(12, 8, 9));
    p.drawEllipse(logoRect);
    static const QPixmap logo(QStringLiteral(":/icon.png"));
    const double dpr = this->devicePixelRatioF();
    const int logoPixels = int((LOGO_SIZE - 12) * dpr);
    auto small = logo.scaled(logoPixels, logoPixels, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    p.drawPixmap(logoRect.adjusted(6, 6, -6, -6), small, QRectF(small.rect()));

    // Who it's from, and a tag saying what it is
    const QRectF header(TEXT_LEFT, GAP + PAD, card.width(), HEADER_HEIGHT);
    const auto nameFont = bannerFont(14, true);
    const auto name = QStringLiteral("Scary");
    p.setFont(nameFont);
    p.setPen(QColor(255, 255, 255));
    p.drawText(header, Qt::AlignLeft | Qt::AlignVCenter, name);

    const auto tagFont = bannerFont(11, true);
    const auto tagText = QStringLiteral("Announcement");
    const QRectF tag(
        header.left() + QFontMetricsF(nameFont).horizontalAdvance(name) + 8,
        header.top() + 1,
        QFontMetricsF(tagFont).horizontalAdvance(tagText) + 14,
        HEADER_HEIGHT - 1);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(227, 16, 28));
    p.drawRoundedRect(tag, tag.height() / 2, tag.height() / 2);
    p.setFont(tagFont);
    p.setPen(QColor(255, 255, 255));
    p.drawText(tag, Qt::AlignCenter, tagText);

    p.setFont(bannerFont(MESSAGE_PIXELS, false));
    p.setPen(QColor(240, 228, 228));
    const auto box = this->messageRect();
    const QFontMetricsF metrics(p.font());
    // Anything past the last line is cut off with "...", and the tooltip has it all
    QString text = this->message_;
    const auto full = metrics.boundingRect(QRectF(0, 0, box.width(), 10000),
                                           Qt::TextWordWrap, text);
    if (full.height() > box.height() + 1)
    {
        while (text.size() > 1 &&
               metrics
                       .boundingRect(QRectF(0, 0, box.width(), 10000),
                                     Qt::TextWordWrap, text + QStringLiteral("..."))
                       .height() > box.height() + 1)
        {
            text.chop(1);
        }
        text = text.trimmed() + QStringLiteral("...");
    }
    p.drawText(box, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, text);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, this->overClose_ ? 46 : 16));
    p.drawEllipse(this->close_);
    p.setPen(QPen(QColor(255, 235, 235), 1.6, Qt::SolidLine, Qt::RoundCap));
    const auto c = this->close_.center();
    p.drawLine(c + QPointF(-4, -4), c + QPointF(4, 4));
    p.drawLine(c + QPointF(4, -4), c + QPointF(-4, 4));
}

void AnnouncementBanner::mouseMoveEvent(QMouseEvent *event)
{
    const bool over = this->close_.contains(event->position());
    if (over != this->overClose_)
    {
        this->overClose_ = over;
        this->setCursor(over ? Qt::PointingHandCursor : Qt::ArrowCursor);
        this->update();
    }
}

void AnnouncementBanner::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton ||
        !this->close_.contains(event->position()))
    {
        return;
    }
    if (auto *parent = this->parentWidget())
    {
        fadeChange(parent);
    }
    this->hide();
    this->deleteLater();
}

void AnnouncementBanner::leaveEvent(QEvent * /*event*/)
{
    this->overClose_ = false;
    this->setCursor(Qt::ArrowCursor);
    this->update();
}

}  // namespace chatterino::solrino
