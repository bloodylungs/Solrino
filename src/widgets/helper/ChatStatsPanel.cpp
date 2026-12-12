#include "widgets/helper/ChatStatsPanel.hpp"

#include "Application.hpp"
#include "common/Channel.hpp"
#include "messages/Emote.hpp"
#include "messages/Message.hpp"
#include "messages/MessageElement.hpp"
#include "singletons/Fonts.hpp"
#include "singletons/Settings.hpp"
#include "singletons/Theme.hpp"
#include "widgets/helper/ChannelView.hpp"
#include "widgets/splits/Split.hpp"

#include <QApplication>
#include <QDateTime>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_set>

namespace chatterino::solrino {

namespace {

constexpr int UPDATE_MS = 2000;
/// Enough for five minutes of nearly every chat; busier ones read them all
constexpr size_t RECENT_MESSAGES = 2000;

}  // namespace

ChatStats ChatStats::of(const ChannelPtr &channel)
{
    ChatStats stats;
    if (channel == nullptr)
    {
        return stats;
    }
    const auto cutoff =
        QDateTime::currentDateTime().addSecs(-60 * WINDOW_MINUTES);
    auto messages = channel->getMessageSnapshot(RECENT_MESSAGES);
    if (messages.size() == RECENT_MESSAGES &&
        messages.front()->serverReceivedTime > cutoff)
    {
        messages = channel->getMessageSnapshot();
    }

    std::unordered_set<QString> chatters;
    std::map<QString, int> emotes;
    for (auto it = messages.rbegin(); it != messages.rend(); ++it)
    {
        const auto &message = *it;
        if (message->flags.has(MessageFlag::System) ||
            !message->serverReceivedTime.isValid())
        {
            continue;
        }
        if (message->serverReceivedTime < cutoff)
        {
            break;
        }
        const auto &who = message->loginName.isEmpty() ? message->userID
                                                       : message->loginName;
        if (who.isEmpty())
        {
            continue;
        }
        ++stats.messages;
        chatters.insert(who);
        for (const auto &element : message->elements)
        {
            const auto *emote =
                dynamic_cast<const EmoteElement *>(element.get());
            if (emote != nullptr && emote->getEmote() != nullptr)
            {
                emotes[emote->getEmote()->name.string] += 1;
            }
        }
    }
    stats.chatters = int(chatters.size());
    stats.perMinute = double(stats.messages) / WINDOW_MINUTES;
    stats.topEmotes.assign(emotes.begin(), emotes.end());
    std::ranges::stable_sort(stats.topEmotes, [](const auto &a, const auto &b) {
        return a.second > b.second;
    });
    stats.topEmotes.resize(std::min<size_t>(5, stats.topEmotes.size()));
    return stats;
}

bool ChatStatsPanel::isOn(const QString &channelName)
{
    return !channelName.isEmpty() &&
           getSettings()->solrinoChatStatsInChat.getValue().contains(
               channelName, Qt::CaseInsensitive);
}

void ChatStatsPanel::setOn(const QString &channelName, bool on)
{
    auto channels = getSettings()->solrinoChatStatsInChat.getValue();
    channels.removeIf([&channelName](const QString &name) {
        return name.compare(channelName, Qt::CaseInsensitive) == 0;
    });
    if (on && !channelName.isEmpty())
    {
        channels.append(channelName.toLower());
    }
    getSettings()->solrinoChatStatsInChat = channels;
    getSettings()->requestSave();
    refreshAll();
}

void ChatStatsPanel::refreshAll()
{
    for (auto *widget : QApplication::allWidgets())
    {
        if (auto *split = dynamic_cast<Split *>(widget))
        {
            refresh(split);
        }
    }
}

void ChatStatsPanel::refresh(Split *split)
{
    ChatStatsPanel *panel = nullptr;
    for (auto *child : split->getChannelView().children())
    {
        if ((panel = dynamic_cast<ChatStatsPanel *>(child)) != nullptr)
        {
            break;
        }
    }
    const auto channel = split->getSelectedChannel();
    if (channel == nullptr || !isOn(channel->getName()))
    {
        if (panel != nullptr)
        {
            panel->hide();
            panel->deleteLater();
        }
        return;
    }
    if (panel == nullptr)
    {
        panel = new ChatStatsPanel(split);
    }
    panel->update_();
    panel->show();
    panel->raise();
}

ChatStatsPanel::ChatStatsPanel(Split *split)
    : QWidget(&split->getChannelView())
    , split_(split)
{
    this->setMouseTracking(true);
    this->setCursor(Qt::ArrowCursor);
    this->parentWidget()->installEventFilter(this);
    this->timer_.setInterval(UPDATE_MS);
    QObject::connect(&this->timer_, &QTimer::timeout, this, [this] {
        this->update_();
    });
}

void ChatStatsPanel::update_()
{
    if (this->split_ == nullptr)
    {
        return;
    }
    const auto stats = ChatStats::of(this->split_->getSelectedChannel());
    this->lines_ = {
        QStringLiteral("Messages per minute: %1")
            .arg(stats.perMinute, 0, 'f', 1),
        QStringLiteral("Unique chatters: %1").arg(stats.chatters),
        QStringLiteral("Messages: %1").arg(stats.messages),
    };
    int place = 0;
    for (const auto &[name, count] : stats.topEmotes)
    {
        this->lines_.append(QStringLiteral("Top emote %1: %2 (%3)")
                                .arg(++place)
                                .arg(name)
                                .arg(count));
    }
    this->place();
    this->update();
}

void ChatStatsPanel::place()
{
    if (this->split_ == nullptr)
    {
        return;
    }
    const float scale = this->split_->scale();
    const auto metrics =
        getApp()->getFonts()->getFontMetrics(FontStyle::UiMedium, scale);
    double widest = metrics.horizontalAdvance(QStringLiteral("Chat stats")) +
                    (24 * scale);
    for (const auto &line : this->lines_)
    {
        widest = std::max(widest, double(metrics.horizontalAdvance(line)));
    }
    const auto *view = this->parentWidget();
    // Clear of the scrollbar, and never wider than most of the chat
    const int right = int(22 * scale);
    const int width = std::min(int(std::ceil(widest + (22 * scale))),
                               std::max(60, view->width() - (2 * right)));
    const int height = int((metrics.height() * (this->lines_.size() + 1)) +
                           (16 * scale));
    this->setGeometry(view->width() - right - width, int(6 * scale), width,
                      height);
}

QRect ChatStatsPanel::closeRect() const
{
    const float scale = this->split_ ? this->split_->scale() : 1.F;
    const int size = int(18 * scale);
    return {this->width() - size - int(3 * scale), int(3 * scale), size, size};
}

void ChatStatsPanel::paintEvent(QPaintEvent * /*event*/)
{
    if (this->split_ == nullptr)
    {
        return;
    }
    const float scale = this->split_->scale();
    const auto *theme = getTheme();
    auto *fonts = getApp()->getFonts();
    const auto metrics = fonts->getFontMetrics(FontStyle::UiMedium, scale);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    auto background = theme->window.background;
    background.setAlpha(225);
    painter.setPen(theme->tabs.dividerLine);
    painter.setBrush(background);
    painter.drawRoundedRect(QRectF(this->rect()).adjusted(0.5, 0.5, -0.5, -0.5),
                            5 * scale, 5 * scale);

    const double left = 9 * scale;
    const double room = this->width() - (2 * left);
    double y = (6 * scale) + metrics.ascent();
    auto bold = fonts->getFont(FontStyle::UiMedium, scale);
    const auto regular = bold;
    bold.setBold(true);
    painter.setPen(theme->window.text);
    painter.setFont(bold);
    painter.drawText(QPointF(left, y), QStringLiteral("Chat stats"));
    painter.setFont(regular);
    y += (3 * scale);
    for (const auto &line : this->lines_)
    {
        y += metrics.height();
        painter.drawText(QPointF(left, y),
                         metrics.elidedText(line, Qt::ElideRight, room));
    }

    const auto close = QRectF(this->closeRect())
                           .adjusted(5 * scale, 5 * scale, -5 * scale,
                                     -5 * scale);
    auto color = theme->window.text;
    color.setAlpha(this->overClose_ ? 255 : 130);
    painter.setPen(QPen(color, 1.5 * scale));
    painter.drawLine(close.topLeft(), close.bottomRight());
    painter.drawLine(close.topRight(), close.bottomLeft());
}

bool ChatStatsPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == this->parentWidget() && event->type() == QEvent::Resize)
    {
        this->place();
    }
    return QWidget::eventFilter(watched, event);
}

void ChatStatsPanel::mouseMoveEvent(QMouseEvent *event)
{
    const bool over = this->closeRect().contains(event->pos());
    if (over != this->overClose_)
    {
        this->overClose_ = over;
        this->setCursor(over ? Qt::PointingHandCursor : Qt::ArrowCursor);
        this->update();
    }
    event->accept();
}

void ChatStatsPanel::mousePressEvent(QMouseEvent *event)
{
    event->accept();
    if (event->button() != Qt::LeftButton ||
        !this->closeRect().contains(event->pos()) || this->split_ == nullptr)
    {
        return;
    }
    if (const auto channel = this->split_->getSelectedChannel())
    {
        // After this event: turning it off removes the panel
        QTimer::singleShot(0, qApp, [name = channel->getName()] {
            ChatStatsPanel::setOn(name, false);
        });
    }
}

void ChatStatsPanel::leaveEvent(QEvent * /*event*/)
{
    this->overClose_ = false;
    this->update();
}

void ChatStatsPanel::wheelEvent(QWheelEvent *event)
{
    // Not handled here, so the chat under it scrolls
    event->ignore();
}

void ChatStatsPanel::showEvent(QShowEvent * /*event*/)
{
    this->update_();
    this->timer_.start();
}

void ChatStatsPanel::hideEvent(QHideEvent * /*event*/)
{
    this->timer_.stop();
}

}  // namespace chatterino::solrino
