#pragma once

#include "widgets/settingspages/SettingsPage.hpp"

#include <pajlada/signals/signalholder.hpp>
#include <QTimer>

class QLabel;
class QLineEdit;
class QListWidget;
class QVBoxLayout;

namespace chatterino {

/// Pick games and the key that switches your stream to each.
class GameKeysPage : public SettingsPage
{
public:
    GameKeysPage();

protected:
    void hideEvent(QHideEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void rebuildGames();
    void search();

    QVBoxLayout *games_ = nullptr;
    QLabel *status_ = nullptr;
    QLineEdit *search_ = nullptr;
    QListWidget *results_ = nullptr;
    QTimer searchDelay_;
    int searchNumber_ = 0;
    pajlada::Signals::SignalHolder connections_;
};

}  // namespace chatterino
