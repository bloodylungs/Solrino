#include "widgets/settingspages/GameKeysPage.hpp"

#include "providers/twitch/ChannelManagement.hpp"
#include "singletons/Settings.hpp"
#include "singletons/SolrinoGameKeys.hpp"

#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace chatterino {

GameKeysPage::GameKeysPage()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto *content = new QWidget;
    scroll->setWidget(content);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);

    auto *intro = new QLabel(
        "Give a game a key, and pressing it switches your stream's game on "
        "Twitch. It always changes your own channel, whatever chat you're "
        "looking at.\n\n"
        "So a key can't go off while you type or play, it has to be two of "
        "Ctrl, Alt and Shift with a letter, number or F key, like "
        "Ctrl+Shift+1. F13 to F24 work on their own, which is handy for a "
        "Stream Deck or a mouse with extra buttons.");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *s = getSettings();
    layout->addWidget(
        this->createCheckBox("Turn game keys on", s->solrinoGameKeysOn));
#ifdef Q_OS_WIN
    layout->addWidget(this->createCheckBox(
        "Work everywhere, even while a game is in front",
        s->solrinoGameKeysEverywhere,
        "Off: the keys only work while Solrino is the window you're using.\n"
        "On: they work in games and other apps too. Those apps won't get "
        "these key combinations while Solrino is open."));
#endif
    layout->addWidget(this->createCheckBox(
        "Show a small note on screen when the game switches",
        s->solrinoGameKeysNote,
        "It's at the top of your main screen for a moment. Clicks and keys go "
        "straight through it."));

    this->games_ = new QVBoxLayout();
    this->games_->setSpacing(6);
    layout->addLayout(this->games_);

    this->status_ = new QLabel;
    this->status_->setWordWrap(true);
    layout->addWidget(this->status_);

    this->search_ = new QLineEdit;
    this->search_->setPlaceholderText("Search for a game to add...");
    this->search_->setClearButtonEnabled(true);
    layout->addWidget(this->search_);
    this->results_ = new QListWidget;
    this->results_->setFixedHeight(170);
    this->results_->hide();
    layout->addWidget(this->results_);
    layout->addStretch(1);

    this->searchDelay_.setSingleShot(true);
    this->searchDelay_.setInterval(300);
    QObject::connect(&this->searchDelay_, &QTimer::timeout, this, [this] {
        this->search();
    });
    QObject::connect(this->search_, &QLineEdit::textChanged, this, [this] {
        this->searchDelay_.start();
    });
    const auto addResult = [this](QListWidgetItem *item) {
        const auto id = item->data(Qt::UserRole).toString();
        if (id.isEmpty())
        {
            return;
        }
        const auto name = item->text();
        this->status_->setText(
            QStringLiteral("Added %1. Click its key box and press the keys you "
                           "want.")
                .arg(name));
        this->search_->clear();
        SolrinoGameKeys::instance().add(id, name);
    };
    QObject::connect(this->results_, &QListWidget::itemClicked, this,
                     addResult);

    auto &keys = SolrinoGameKeys::instance();
    this->connections_.managedConnect(keys.changed, [this] {
        // Not while a row's own button or key box is still working
        QTimer::singleShot(0, this, [this] {
            this->rebuildGames();
        });
    });
    this->connections_.managedConnect(keys.switched,
                                      [this](const QString &text) {
                                          this->status_->setText(text);
                                      });
    this->rebuildGames();
}

void GameKeysPage::hideEvent(QHideEvent *event)
{
    SolrinoGameKeys::instance().setPaused(false);
    SettingsPage::hideEvent(event);
}

bool GameKeysPage::eventFilter(QObject *watched, QEvent *event)
{
    // The keys must not switch games while one is being chosen
    if (event->type() == QEvent::FocusIn)
    {
        SolrinoGameKeys::instance().setPaused(true);
    }
    else if (event->type() == QEvent::FocusOut)
    {
        SolrinoGameKeys::instance().setPaused(false);
    }
    return SettingsPage::eventFilter(watched, event);
}

void GameKeysPage::rebuildGames()
{
    while (auto *item = this->games_->takeAt(0))
    {
        if (auto *widget = item->widget())
        {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    auto &keys = SolrinoGameKeys::instance();
    for (const auto &game : keys.games())
    {
        auto *row = new QWidget;
        auto *line = new QHBoxLayout(row);
        line->setContentsMargins(0, 0, 0, 0);

        auto *name = new QLabel(game.name);
        name->setTextFormat(Qt::PlainText);
        line->addWidget(name, 1);
        if (keys.isTaken(game.id))
        {
            auto *taken = new QLabel("Used by another app");
            taken->setToolTip("Another app has this key, so it only works "
                              "while Solrino is in front. Pick another one.");
            line->addWidget(taken);
        }

        auto *edit = new QKeySequenceEdit(game.key);
        edit->setMaximumSequenceLength(1);
        edit->setClearButtonEnabled(true);
        edit->setFixedWidth(170);
        edit->installEventFilter(this);
        QObject::connect(
            edit, &QKeySequenceEdit::keySequenceChanged, this,
            [this, edit, id = game.id, old = game.key,
             gameName = game.name](const QKeySequence &key) {
                if (key == old)
                {
                    return;
                }
                const auto problem =
                    SolrinoGameKeys::instance().setKey(id, key);
                if (problem.isEmpty())
                {
                    this->status_->setText(
                        key.isEmpty()
                            ? QStringLiteral("%1 has no key now.").arg(gameName)
                            : QStringLiteral("%1 switches to %2.")
                                  .arg(key.toString(QKeySequence::NativeText),
                                       gameName));
                    return;
                }
                this->status_->setText(problem);
                QTimer::singleShot(0, edit, [edit, old] {
                    const QSignalBlocker blocker(edit);
                    edit->setKeySequence(old);
                });
            });
        line->addWidget(edit);

        auto *now = new QPushButton("Switch now");
        QObject::connect(now, &QPushButton::clicked, this, [id = game.id] {
            SolrinoGameKeys::instance().switchTo(id);
        });
        line->addWidget(now);
        auto *remove = new QPushButton("Remove");
        QObject::connect(remove, &QPushButton::clicked, this, [id = game.id] {
            SolrinoGameKeys::instance().remove(id);
        });
        line->addWidget(remove);
        this->games_->addWidget(row);
    }
}

void GameKeysPage::search()
{
    const auto query = this->search_->text().trimmed();
    const int number = ++this->searchNumber_;
    this->results_->clear();
    this->results_->setVisible(!query.isEmpty());
    if (query.isEmpty())
    {
        return;
    }
    const auto say = [this](const QString &text) {
        this->results_->clear();
        this->results_->addItem(text);
    };
    say("Searching...");
    const QPointer<GameKeysPage> self(this);
    ChannelManagement::searchCategories(
        query,
        [self, number, query,
         say](std::vector<ChannelManagementCategory> found) {
            if (self == nullptr || number != self->searchNumber_)
            {
                return;
            }
            ChannelManagement::rankCategoryResults(found, query);
            if (found.empty())
            {
                say("No game found.");
                return;
            }
            self->results_->clear();
            for (const auto &category : found)
            {
                auto *item =
                    new QListWidgetItem(category.name, self->results_);
                item->setData(Qt::UserRole, category.id);
            }
        },
        [self, number, say](const QString &error) {
            if (self != nullptr && number == self->searchNumber_)
            {
                say(error);
            }
        });
}

}  // namespace chatterino
