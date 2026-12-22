#include "singletons/SolrinoGameKeys.hpp"

#include "Application.hpp"
#include "common/Channel.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "controllers/hotkeys/HotkeyController.hpp"
#include "providers/twitch/ChannelManagement.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "providers/twitch/TwitchChannel.hpp"
#include "providers/twitch/TwitchIrcServer.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"
#include "widgets/Window.hpp"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

#ifdef Q_OS_WIN
struct NativeKey {
    UINT modifiers = 0;
    UINT key = 0;
};

std::optional<NativeKey> toNative(const QKeySequence &sequence)
{
    const auto combination = sequence[0];
    const auto key = combination.key();
    const auto modifiers = combination.keyboardModifiers();
    NativeKey native;
    // Holding the key down counts once
    native.modifiers = MOD_NOREPEAT;
    if (modifiers.testFlag(Qt::ControlModifier))
    {
        native.modifiers |= MOD_CONTROL;
    }
    if (modifiers.testFlag(Qt::AltModifier))
    {
        native.modifiers |= MOD_ALT;
    }
    if (modifiers.testFlag(Qt::ShiftModifier))
    {
        native.modifiers |= MOD_SHIFT;
    }

    if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
    {
        native.key = VK_F1 + UINT(key - Qt::Key_F1);
    }
    else if (key >= Qt::Key_0 && key <= Qt::Key_9)
    {
        native.key = modifiers.testFlag(Qt::KeypadModifier)
                         ? VK_NUMPAD0 + UINT(key - Qt::Key_0)
                         : UINT(key);
    }
    else if (key >= Qt::Key_A && key <= Qt::Key_Z)
    {
        native.key = UINT(key);
    }
    else
    {
        return std::nullopt;
    }
    return native;
}
#endif

bool isUsableKey(Qt::Key key)
{
    return (key >= Qt::Key_F1 && key <= Qt::Key_F24) ||
           (key >= Qt::Key_0 && key <= Qt::Key_9) ||
           (key >= Qt::Key_A && key <= Qt::Key_Z);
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
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        this->releaseKeys();
        qApp->removeNativeEventFilter(this);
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
    this->games_.push_back({id, name, {}});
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

QString SolrinoGameKeys::setKey(const QString &id, const QKeySequence &key)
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
    if (key.count() != 1 || !isUsableKey(key[0].key()))
    {
        return QStringLiteral("Use a letter, a number or an F key.");
    }
    const auto modifiers = key[0].keyboardModifiers();
    if (modifiers.testFlag(Qt::MetaModifier))
    {
        return QStringLiteral("The Windows key is used by Windows itself.");
    }
    const bool extraKey =
        key[0].key() >= Qt::Key_F13 && key[0].key() <= Qt::Key_F24;
    const bool ctrl = modifiers.testFlag(Qt::ControlModifier);
    const bool alt = modifiers.testFlag(Qt::AltModifier);
    const bool shift = modifiers.testFlag(Qt::ShiftModifier);
    if (!extraKey)
    {
        if (int(ctrl) + int(alt) + int(shift) < 2)
        {
            return QStringLiteral(
                "Hold two of Ctrl, Alt and Shift too, so it can't go off while "
                "you type or play.");
        }
        const bool functionKey =
            key[0].key() >= Qt::Key_F1 && key[0].key() <= Qt::Key_F12;
        if (ctrl && alt && !shift && !functionKey)
        {
            return QStringLiteral("Ctrl+Alt with a letter or number types "
                                  "symbols on some keyboards. Add Shift, or "
                                  "use an F key.");
        }
    }
    for (const auto &game : this->games_)
    {
        if (game.id != gameId && game.key == key)
        {
            return QStringLiteral("%1 already uses that key.").arg(game.name);
        }
    }
    if (const auto name = getApp()->getHotkeys()->nameOfHotkeyWith(key);
        !name.isEmpty())
    {
        return QStringLiteral("Solrino already uses that key for \"%1\".")
            .arg(name);
    }
    return {};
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
                                     QKeySequence::PortableText)};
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
        if (getSettings()->solrinoGameKeysEverywhere)
        {
            const auto native = toNative(game.key);
            if (native && ::RegisterHotKey(
                              nullptr,
                              FIRST_HOTKEY_ID + int(this->registered_.size()),
                              native->modifiers, native->key))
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
                             this->switchTo(id);
                         });
        this->shortcuts_.emplace_back(shortcut);
    }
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
    this->switchTo(this->registered_.at(at));
    return true;
#else
    (void)message;
    return false;
#endif
}

void SolrinoGameKeys::report(const QString &text)
{
    this->switched.invoke(text);
    if (getSettings()->solrinoGameKeysNote)
    {
        showNote(text);
    }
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
