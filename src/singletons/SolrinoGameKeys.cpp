#include "singletons/SolrinoGameKeys.hpp"

#include "Application.hpp"
#include "common/QLogging.hpp"
#include "common/Channel.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "controllers/hotkeys/HotkeyController.hpp"
#include "providers/twitch/ChannelManagement.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "providers/twitch/TwitchChannel.hpp"
#include "providers/twitch/TwitchIrcServer.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"
#include "widgets/helper/ResizingTextEdit.hpp"
#include "widgets/Notebook.hpp"
#include "widgets/splits/SolrinoQuickGames.hpp"
#include "widgets/splits/Split.hpp"
#include "widgets/splits/SplitContainer.hpp"
#include "widgets/Window.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QScreen>
#include <QShortcut>
#include <QTimer>

#include <algorithm>
#include <memory>
#include <optional>

#ifdef Q_OS_WIN
#    include <Windows.h>
#endif

namespace chatterino {

namespace {

constexpr size_t MAX_GAMES = 50;
/// The first number Windows knows our keys by
constexpr int FIRST_HOTKEY_ID = 0x5200;

/// A line at the top of the screen that clicks and keys go straight through
void showNote(const QString &text)
{
    static QPointer<QLabel> note;
    if (note != nullptr)
    {
        note->close();
    }
    note = new QLabel(text, nullptr,
                      Qt::ToolTip | Qt::FramelessWindowHint |
                          Qt::WindowStaysOnTopHint |
                          Qt::WindowTransparentForInput |
                          Qt::WindowDoesNotAcceptFocus);
    note->setAttribute(Qt::WA_ShowWithoutActivating);
    note->setAttribute(Qt::WA_TransparentForMouseEvents);
    note->setAttribute(Qt::WA_DeleteOnClose);
    note->setStyleSheet(QStringLiteral(
        "background:#18181b;color:#efeff1;border:1px solid #3a3a42;"
        "padding:8px 14px;font-size:14px;"));
    note->setTextFormat(Qt::PlainText);
    note->adjustSize();
    if (const auto *screen = QGuiApplication::primaryScreen())
    {
        const auto area = screen->availableGeometry();
        note->move(area.center().x() - note->width() / 2, area.top() + 24);
    }
    note->show();
    QTimer::singleShot(2500, note.data(), &QWidget::close);
}

/// The number Windows knows a key by, for keys saved without one
int nativeOf(const QKeySequence &sequence)
{
#ifdef Q_OS_WIN
    if (sequence.isEmpty())
    {
        return 0;
    }
    const auto key = sequence[0].key();
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
    {
        return VK_F1 + int(key - Qt::Key_F1);
    }
    if ((key >= Qt::Key_0 && key <= Qt::Key_9) ||
        (key >= Qt::Key_A && key <= Qt::Key_Z))
    {
        return int(key);
    }
#else
    (void)sequence;
#endif
    return 0;
}

bool isFunctionKey(Qt::Key key)
{
    return key >= Qt::Key_F1 && key <= Qt::Key_F24;
}

/// Whether nothing else is likely to need this key, so Solrino can have it to
/// itself. Anything else would stop typing in every app.
bool canBeOurs(const QKeySequence &sequence)
{
    const auto key = sequence[0].key();
    const auto modifiers = sequence[0].keyboardModifiers();
    const bool ctrl = modifiers.testFlag(Qt::ControlModifier);
    const bool alt = modifiers.testFlag(Qt::AltModifier);
    const bool shift = modifiers.testFlag(Qt::ShiftModifier);
    if (key >= Qt::Key_F13 && key <= Qt::Key_F24)
    {
        return true;
    }
    if (int(ctrl) + int(alt) + int(shift) < 2)
    {
        return false;
    }
    // Ctrl+Alt types symbols on some keyboards
    return shift || isFunctionKey(key);
}

/// Whether something is being written in Solrino. The chat box has the cursor
/// nearly all the time, so that only counts once there's something in it.
bool isTypingInSolrino()
{
    const auto *focused = QApplication::focusWidget();
    if (focused == nullptr ||
        !focused->testAttribute(Qt::WA_InputMethodEnabled))
    {
        return false;
    }
    if (const auto *chat = dynamic_cast<const ResizingTextEdit *>(focused))
    {
        return !chat->toPlainText().isEmpty();
    }
    return true;
}

/// The chat being used right now, if it's someone else's and you're a mod
/// there. Nothing while another app is in front, so a key pressed in a game
/// can't change somebody else's stream.
std::shared_ptr<TwitchChannel> moddedChatInFront()
{
    if (QGuiApplication::applicationState() != Qt::ApplicationActive)
    {
        return nullptr;
    }
    auto *window = dynamic_cast<Window *>(QApplication::activeWindow());
    if (window == nullptr)
    {
        return nullptr;
    }
    const auto *page = window->getNotebook().getSelectedPage();
    const auto *split = page == nullptr ? nullptr : page->getSelectedSplit();
    if (split == nullptr)
    {
        return nullptr;
    }
    auto channel =
        std::dynamic_pointer_cast<TwitchChannel>(split->getSelectedChannel());
    if (channel == nullptr || channel->isEmpty() || channel->isBroadcaster() ||
        !channel->hasModRights())
    {
        return nullptr;
    }
    return channel;
}

}  // namespace

SolrinoGameKeys &SolrinoGameKeys::instance()
{
    static auto *keys = new SolrinoGameKeys();
    return *keys;
}

void SolrinoGameKeys::start()
{
    this->load();
    qApp->installNativeEventFilter(this);
    qApp->installEventFilter(this);
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        this->releaseKeys();
        qApp->removeNativeEventFilter(this);
        qApp->removeEventFilter(this);
    });
    getSettings()->solrinoGameKeysOn.connect(
        [this](bool, auto) {
            this->applyKeys();
            this->changed.invoke();
        },
        this->connections_, false);
    getSettings()->solrinoGameKeysEverywhere.connect(
        [this](bool, auto) {
            this->applyKeys();
            this->changed.invoke();
        },
        this->connections_, false);
    this->watchTimer_.setInterval(20);
    this->watchTimer_.setTimerType(Qt::PreciseTimer);
    QObject::connect(&this->watchTimer_, &QTimer::timeout, this, [this] {
        this->checkWatched();
    });
    // The windows have to be there first
    QTimer::singleShot(0, this, [this] {
        this->applyKeys();
    });
}

const std::vector<SolrinoGameKeys::Game> &SolrinoGameKeys::games() const
{
    return this->games_;
}

void SolrinoGameKeys::add(const QString &id, const QString &name)
{
    if (id.isEmpty() || name.isEmpty() || this->games_.size() >= MAX_GAMES ||
        std::ranges::any_of(this->games_, [&](const auto &game) {
            return game.id == id;
        }))
    {
        return;
    }
    this->games_.push_back({id, name, {}, 0});
    this->save();
    this->changed.invoke();
}

void SolrinoGameKeys::remove(const QString &id)
{
    std::erase_if(this->games_, [&](const auto &game) {
        return game.id == id;
    });
    this->save();
    this->applyKeys();
    this->changed.invoke();
}

QString SolrinoGameKeys::setKey(const QString &id, const QKeySequence &key,
                                int native)
{
    if (!key.isEmpty())
    {
        if (auto problem = this->problemWith(key, id); !problem.isEmpty())
        {
            return problem;
        }
    }
    for (auto &game : this->games_)
    {
        if (game.id == id)
        {
            game.key = key;
            game.native = native != 0 ? native : nativeOf(key);
        }
    }
    this->save();
    this->applyKeys();
    this->changed.invoke();
    return {};
}

QString SolrinoGameKeys::problemWith(const QKeySequence &key,
                                     const QString &gameId) const
{
    if (key.count() != 1)
    {
        return QStringLiteral("That key can't be used.");
    }
    if (key[0].keyboardModifiers().testFlag(Qt::MetaModifier))
    {
        return QStringLiteral("The Windows key is used by Windows itself.");
    }
    for (const auto &game : this->games_)
    {
        if (game.id != gameId && game.key == key)
        {
            return QStringLiteral("%1 already uses that key.").arg(game.name);
        }
    }
    return {};
}

QString SolrinoGameKeys::adviceFor(const QKeySequence &key) const
{
    if (key.isEmpty())
    {
        return {};
    }
    QStringList advice;
    if (const auto name = getApp()->getHotkeys()->nameOfHotkeyWith(key);
        !name.isEmpty())
    {
        advice.append(QStringLiteral("Solrino used this key for \"%1\". Now "
                                     "it switches your game instead.")
                          .arg(name));
    }
    const auto modifiers = key[0].keyboardModifiers();
    const bool types = !isFunctionKey(key[0].key()) &&
                       !modifiers.testFlag(Qt::ControlModifier) &&
                       !modifiers.testFlag(Qt::AltModifier);
    if (types)
    {
        advice.append(QStringLiteral(
            "In a chat it works while your message box is empty."));
        advice.append(
            getSettings()->solrinoGameKeysEverywhere
                ? QStringLiteral(
                      "Typing it in another app switches your game too.")
                : QStringLiteral("To use it while you're in a game, turn on "
                                 "\"Work everywhere\"."));
    }
    return advice.join(u' ');
}

QString SolrinoGameKeys::nameOf(const QKeySequence &key)
{
    const auto name = key.toString(QKeySequence::NativeText);
    return name.trimmed().isEmpty() ? QStringLiteral("This key") : name;
}

void SolrinoGameKeys::load()
{
    this->games_.clear();
    const auto saved =
        QJsonDocument::fromJson(
            getSettings()->solrinoGameKeys.getValue().toUtf8())
            .array();
    for (const auto &value : saved)
    {
        const auto json = value.toObject();
        Game game{
            json["id"].toString(), json["name"].toString(),
            QKeySequence::fromString(json["key"].toString(),
                                     QKeySequence::PortableText),
            json["native"].toInt()};
        if (game.native <= 0 || game.native > 254)
        {
            game.native = nativeOf(game.key);
        }
        if (!game.id.isEmpty() && !game.name.isEmpty() &&
            this->games_.size() < MAX_GAMES)
        {
            this->games_.push_back(std::move(game));
        }
    }
}

void SolrinoGameKeys::save()
{
    QJsonArray games;
    for (const auto &game : this->games_)
    {
        games.append(QJsonObject{
            {"id", game.id},
            {"name", game.name},
            {"key", game.key.toString(QKeySequence::PortableText)},
            {"native", game.native},
        });
    }
    getSettings()->solrinoGameKeys = QString::fromUtf8(
        QJsonDocument(games).toJson(QJsonDocument::Compact));
}

void SolrinoGameKeys::setPaused(bool paused)
{
    if (this->paused_ != paused)
    {
        this->paused_ = paused;
        this->applyKeys();
    }
}

bool SolrinoGameKeys::isTaken(const QString &id) const
{
    return this->taken_.contains(id);
}

void SolrinoGameKeys::releaseKeys()
{
    for (const auto &shortcut : this->shortcuts_)
    {
        delete shortcut.data();
    }
    this->shortcuts_.clear();
    this->watched_.clear();
    this->watchTimer_.stop();
#ifdef Q_OS_WIN
    for (int i = 0; i < int(this->registered_.size()); ++i)
    {
        ::UnregisterHotKey(nullptr, FIRST_HOTKEY_ID + i);
    }
#endif
    this->registered_.clear();
    this->taken_.clear();
}

void SolrinoGameKeys::applyKeys()
{
    this->releaseKeys();
    if (this->paused_ || !getSettings()->solrinoGameKeysOn)
    {
        return;
    }
    for (const auto &game : this->games_)
    {
        // Checked again: the settings file could hold anything
        if (game.key.isEmpty() ||
            !this->problemWith(game.key, game.id).isEmpty())
        {
            continue;
        }
#ifdef Q_OS_WIN
        const auto modifiers = game.key[0].keyboardModifiers();
        if (!canBeOurs(game.key) && game.native != 0)
        {
            this->watched_.push_back(
                {game.id, game.native,
                 modifiers & (Qt::ControlModifier | Qt::AltModifier |
                              Qt::ShiftModifier)});
            // In Solrino itself eventFilter sees them
            if (getSettings()->solrinoGameKeysEverywhere)
            {
                this->watchTimer_.start();
            }
            continue;
        }
        if (getSettings()->solrinoGameKeysEverywhere)
        {
            // Holding the key down counts once
            UINT with = MOD_NOREPEAT;
            with |= modifiers.testFlag(Qt::ControlModifier) ? MOD_CONTROL : 0;
            with |= modifiers.testFlag(Qt::AltModifier) ? MOD_ALT : 0;
            with |= modifiers.testFlag(Qt::ShiftModifier) ? MOD_SHIFT : 0;
            if (game.native != 0 &&
                ::RegisterHotKey(nullptr,
                                 FIRST_HOTKEY_ID +
                                     int(this->registered_.size()),
                                 with, UINT(game.native)))
            {
                this->registered_.append(game.id);
                continue;
            }
            // Still works in Solrino itself
            this->taken_.append(game.id);
        }
#endif
        auto *shortcut = new QShortcut(
            game.key, &getApp()->getWindows()->getMainWindow());
        shortcut->setContext(Qt::ApplicationShortcut);
        shortcut->setAutoRepeat(false);
        QObject::connect(shortcut, &QShortcut::activated, this,
                         [this, id = game.id] {
                             this->pressed(id);
                         });
        this->shortcuts_.emplace_back(shortcut);
    }
}

void SolrinoGameKeys::checkWatched()
{
#ifdef Q_OS_WIN
    const auto isDown = [](int key) {
        return (::GetAsyncKeyState(key) & 0x8000) != 0;
    };
    Qt::KeyboardModifiers held;
    held.setFlag(Qt::ControlModifier, isDown(VK_CONTROL));
    held.setFlag(Qt::AltModifier, isDown(VK_MENU));
    held.setFlag(Qt::ShiftModifier, isDown(VK_SHIFT));
    const bool windows = isDown(VK_LWIN) || isDown(VK_RWIN);
    const bool here =
        QGuiApplication::applicationState() == Qt::ApplicationActive;

    QString pressed;
    for (auto &key : this->watched_)
    {
        const auto state = ::GetAsyncKeyState(key.native);
        const bool down = (state & 0x8000) != 0;
        // The last bit is for a press so short that it's over already
        const bool started = !key.down && (down || (state & 1) != 0);
        // Starts as down, so the press that chose the key doesn't count
        key.down = down;
        if (started && !windows && !here && held == key.modifiers)
        {
            pressed = key.gameId;
        }
    }
    // Last: switching can change the list
    if (!pressed.isEmpty())
    {
        this->switchTo(pressed);
    }
#endif
}

bool SolrinoGameKeys::eventFilter(QObject *object, QEvent *event)
{
    // ShortcutOverride comes before every key press, and before Solrino's own
    // shortcuts
    const auto type = event->type();
    if (type != QEvent::ShortcutOverride && type != QEvent::KeyPress &&
        type != QEvent::KeyRelease)
    {
        return QObject::eventFilter(object, event);
    }
    const auto *key = static_cast<QKeyEvent *>(event);
    const int native = int(key->nativeVirtualKey());
    if (type == QEvent::KeyRelease)
    {
        if (native == this->heldHere_ && !key->isAutoRepeat())
        {
            this->heldHere_ = 0;
        }
        return false;
    }
    if (native == 0 || this->watched_.empty())
    {
        return false;
    }
    if (type == QEvent::ShortcutOverride && !key->isAutoRepeat())
    {
        // A new press, also when another window got the last release
        this->heldHere_ = 0;
    }
    if (native == this->heldHere_)
    {
        // Counted already: the rest of this press mustn't type anything
        event->accept();
        return true;
    }
    if (key->isAutoRepeat())
    {
        return false;
    }

    const auto held = key->modifiers() &
                      (Qt::ControlModifier | Qt::AltModifier |
                       Qt::ShiftModifier | Qt::MetaModifier);
    const auto found =
        std::ranges::find_if(this->watched_, [&](const auto &watched) {
            return watched.native == native && watched.modifiers == held;
        });
    if (found == this->watched_.end())
    {
        return false;
    }
#ifdef Q_OS_WIN
    const bool types = !(native >= VK_F1 && native <= VK_F24) &&
                       (held == Qt::NoModifier || held == Qt::ShiftModifier);
#else
    const bool types = true;
#endif
    if (types && isTypingInSolrino())
    {
        return false;
    }
    this->heldHere_ = native;
    event->accept();
    const auto gameId = found->gameId;
    this->pressed(gameId);
    return true;
}

bool SolrinoGameKeys::nativeEventFilter(const QByteArray & /*eventType*/,
                                        void *message, qintptr * /*result*/)
{
#ifdef Q_OS_WIN
    const auto *msg = static_cast<const MSG *>(message);
    if (msg->message != WM_HOTKEY || msg->hwnd != nullptr)
    {
        return false;
    }
    const auto at = int(msg->wParam) - FIRST_HOTKEY_ID;
    if (at < 0 || at >= int(this->registered_.size()))
    {
        return false;
    }
    this->pressed(this->registered_.at(at));
    return true;
#else
    (void)message;
    return false;
#endif
}

void SolrinoGameKeys::report(const QString &text)
{
    qCDebug(chatterinoApp) << "Game keys:" << text;
    this->switched.invoke(text);
    if (getSettings()->solrinoGameKeysNote)
    {
        showNote(text);
    }
}

void SolrinoGameKeys::pressed(const QString &id)
{
    const auto found = std::ranges::find(this->games_, id, &Game::id);
    if (found == this->games_.end())
    {
        return;
    }
    if (const auto channel = moddedChatInFront())
    {
        this->switchIn(channel, *found);
        return;
    }
    this->switchTo(id);
}

void SolrinoGameKeys::switchIn(const std::shared_ptr<TwitchChannel> &channel,
                               const Game &game)
{
    const int press = ++this->press_;
    const ChannelManagementCategory category{
        .id = game.id, .name = game.name, .displayName = game.name};
    const auto account = getApp()->getAccounts()->twitch.getCurrent();

    // Twitch only lets the streamer and their editors change the game. Other
    // mods ask the channel's bot, the same way as the game picker.
    ChannelManagement::verifyAccess(
        channel, false,
        [this, press, channel, category](ChannelManagementAccess) {
            if (press != this->press_)
            {
                return;
            }
            ChannelManagement::updateCategory(
                channel, category,
                [this, press, channel, name = category.name] {
                    solrino::noteGameUsed(name, channel->getName());
                    if (press == this->press_)
                    {
                        this->report(QStringLiteral("Switched %1's game to %2.")
                                         .arg(channel->getName(), name));
                    }
                },
                [this, press, channel](const QString &error) {
                    if (press == this->press_)
                    {
                        this->report(
                            QStringLiteral("Couldn't switch %1's game: %2")
                                .arg(channel->getName(), error));
                    }
                });
        },
        [this, press, channel, category, account](const QString &) {
            // Not after another press, or from another account
            if (press != this->press_ ||
                account != getApp()->getAccounts()->twitch.getCurrent())
            {
                return;
            }
            const auto message = ChannelManagement::gameCommandMessage(
                category.name, solrino::gameCommand(channel->getName()));
            if (message.isEmpty() || !channel->canSendMessage())
            {
                this->report(QStringLiteral("Couldn't switch %1's game.")
                                 .arg(channel->getName()));
                return;
            }
            channel->sendMessage(message);
            solrino::noteGameUsed(category.name, channel->getName());
            this->report(QStringLiteral("Asked %1's bot: %2")
                             .arg(channel->getName(), message));
        });
}

void SolrinoGameKeys::switchTo(const QString &id)
{
    const auto found = std::ranges::find(this->games_, id, &Game::id);
    if (found == this->games_.end())
    {
        return;
    }
    const auto account = getApp()->getAccounts()->twitch.getCurrent();
    if (account->isAnon())
    {
        this->report("Log in to Twitch to switch games.");
        return;
    }
    // Always your own stream, whatever chat you're looking at
    const auto channel = std::dynamic_pointer_cast<TwitchChannel>(
        getApp()->getTwitch()->getOrAddChannel(account->getUserName()));
    if (channel == nullptr)
    {
        this->report("Couldn't find your channel.");
        return;
    }

    const int press = ++this->press_;
    const ChannelManagementCategory category{
        .id = found->id, .name = found->name, .displayName = found->name};
    const auto update = [this, press, channel, category] {
        ChannelManagement::updateCategory(
            channel, category,
            [this, press, channel, name = category.name] {
                const auto text =
                    QStringLiteral("Switched your game to %1.").arg(name);
                channel->addSystemMessage(text);
                if (press == this->press_)
                {
                    this->report(text);
                }
            },
            [this, press](const QString &error) {
                if (press == this->press_)
                {
                    this->report(QStringLiteral("Couldn't switch the game: ") +
                                 error);
                }
            });
    };
    if (!channel->roomId().isEmpty())
    {
        update();
        return;
    }

    // Your channel wasn't open yet: wait for Twitch to say its ID
    auto *timer = new QTimer(this);
    timer->setInterval(250);
    QObject::connect(
        timer, &QTimer::timeout, this,
        [this, timer, press, channel, update,
         tries = std::make_shared<int>(0)] {
            const bool ready = !channel->roomId().isEmpty();
            if (!ready && ++*tries < 40 && press == this->press_)
            {
                return;
            }
            timer->stop();
            timer->deleteLater();
            if (press != this->press_)
            {
                return;
            }
            if (ready)
            {
                update();
            }
            else
            {
                this->report("Couldn't switch the game: Twitch didn't answer.");
            }
        });
    timer->start();
}

}  // namespace chatterino
