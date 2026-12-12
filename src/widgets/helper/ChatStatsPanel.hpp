#pragma once

#include <QPointer>
#include <QString>
#include <QTimer>
#include <QWidget>

#include <memory>
#include <utility>
#include <vector>

namespace chatterino {

class Split;
class Channel;
using ChannelPtr = std::shared_ptr<Channel>;

}  // namespace chatterino

namespace chatterino::solrino {

/// Chat stats over the last few minutes
struct ChatStats {
    static constexpr int WINDOW_MINUTES = 5;

    double perMinute = 0;
    int messages = 0;
    int chatters = 0;
    /// Most used first, at most five
    std::vector<std::pair<QString, int>> topEmotes;

    static ChatStats of(const ChannelPtr &channel);
};

/// The stats drawn in the corner of a chat itself, instead of in a window
class ChatStatsPanel final : public QWidget
{
public:
    static bool isOn(const QString &channelName);
    static void setOn(const QString &channelName, bool on);

    /// Shows, updates or removes the panel of every open split
    static void refreshAll();
    /// Does that for one split, after its channel changed
    static void refresh(Split *split);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    explicit ChatStatsPanel(Split *split);

    void update_();
    void place();
    QRect closeRect() const;

    QPointer<Split> split_;
    QTimer timer_;
    QStringList lines_;
    bool overClose_ = false;
};

}  // namespace chatterino::solrino
