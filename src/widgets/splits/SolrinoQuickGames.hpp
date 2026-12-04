#pragma once

#include "widgets/BaseWidget.hpp"

#include <pajlada/signals/signalholder.hpp>
#include <QString>
#include <QStringList>

#include <vector>

class QHBoxLayout;
class QPushButton;

namespace chatterino {

class Split;

namespace solrino {

/// A channel's own saved games, in the order they were added. Until its list
/// is first changed, that's the saved games already used there.
QStringList channelGames(const QString &channel);

/// Saves a channel's games. Other channels keep their own.
void setChannelGames(const QString &channel, const QStringList &games);

/// A channel's saved games, most used there first. Games used equally go by
/// the overall count, then by the order they were added.
QStringList mostUsedGames(const QString &channel);

/// Counts a game change, overall and for the channel, so the games used most
/// move to the front.
void noteGameUsed(const QString &name, const QString &channel = {});

/// The command a channel uses to change game. Empty until one has been set for
/// that channel, which means !game.
QString gameCommand(const QString &channel);

/// Saves a channel's command. Other channels keep their own.
void setGameCommand(const QString &channel, const QString &command);

}  // namespace solrino

/// A row of small boxes by the chat box. Clicking one sends the channel's game
/// command, normally "!game <name>", to the split's channel straight away. Only moderators and the broadcaster see
/// it, like the game button, and it's only a chat message: a bot in the channel
/// has to act on it.
class SolrinoQuickGames : public BaseWidget
{
public:
    SolrinoQuickGames(Split *split, QWidget *parent);

    /// Whether this user may use it in the current channel.
    void setAllowed(bool allowed);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void scaleChangedEvent(float newScale) override;
    void themeChangedEvent() override;

private:
    void rebuild();
    void watchActiveChannel();
    void updateTooltips();
    QString messageFor(const QString &name) const;
    void send(QPushButton *box, const QString &name);
    void updateVisibility();
    void hideWhatDoesntFit();
    QString boxStyle(bool sent) const;

    Split *split_;
    bool allowed_ = false;
    bool rebuildOnLeave_ = false;
    QHBoxLayout *layout_{};
    std::vector<QPushButton *> boxes_;
    pajlada::Signals::SignalHolder connections_;
    pajlada::Signals::SignalHolder activeChannelConnections_;
};

}  // namespace chatterino
