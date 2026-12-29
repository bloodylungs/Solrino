#pragma once

#include <QKeyEvent>
#include <QKeySequence>
#include <QPushButton>
#include <QString>

#include <functional>
#include <utility>

#ifdef Q_OS_WIN
#    include <Windows.h>
#endif

namespace chatterino {

/// A button that's clicked and then takes the next key pressed, whatever it is.
/// Esc or clicking somewhere else leaves things as they were.
class KeyCaptureButton final : public QPushButton
{
public:
    /// `label` is what it shows while it isn't waiting for a key
    explicit KeyCaptureButton(QString label, QWidget *parent = nullptr)
        : QPushButton(label, parent)
        , label_(std::move(label))
    {
        this->setAutoDefault(false);
        QObject::connect(this, &QPushButton::clicked, this, [this] {
            this->begin();
        });
    }

    ~KeyCaptureButton() override
    {
        // Without telling anyone: they may be gone already
        if (this->waiting_)
        {
            this->releaseKeyboard();
        }
    }

    /// The key, and the number Windows knows it by (0 elsewhere)
    std::function<void(const QKeySequence &, int)> onKey;
    std::function<void(bool)> onWaiting;

    bool isWaiting() const
    {
        return this->waiting_;
    }

protected:
    bool event(QEvent *event) override
    {
        if (this->waiting_)
        {
            switch (event->type())
            {
                case QEvent::ShortcutOverride:
                    // So it comes here instead of doing what it usually does
                    event->accept();
                    return true;
                case QEvent::KeyPress:
                    // Before anything else, or Tab would move on
                    this->take(static_cast<QKeyEvent *>(event));
                    event->accept();
                    return true;
                case QEvent::KeyRelease:
                    event->accept();
                    return true;
                case QEvent::FocusOut:
                case QEvent::Hide:
                    this->end();
                    break;
                default:
                    break;
            }
        }
        return QPushButton::event(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (this->waiting_)
        {
            this->end();
            return;
        }
        QPushButton::mousePressEvent(event);
    }

private:
    void begin()
    {
        if (this->waiting_)
        {
            return;
        }
        this->waiting_ = true;
        this->setText(QStringLiteral("Press any key..."));
        this->setFocus();
        this->grabKeyboard();
        if (this->onWaiting)
        {
            this->onWaiting(true);
        }
    }

    void end()
    {
        this->waiting_ = false;
        this->releaseKeyboard();
        this->setText(this->label_);
        if (this->onWaiting)
        {
            this->onWaiting(false);
        }
    }

    void take(QKeyEvent *event)
    {
        const auto key = event->key();
        if (event->isAutoRepeat() || key == Qt::Key_Control ||
            key == Qt::Key_Shift || key == Qt::Key_Alt ||
            key == Qt::Key_AltGr || key == Qt::Key_Meta)
        {
            // Held for a combination: wait for the rest of it
            return;
        }
        if (key == Qt::Key_Escape && event->modifiers() == Qt::NoModifier)
        {
            this->end();
            return;
        }
        const int native = int(event->nativeVirtualKey());
        auto pressed = Qt::Key(key);
#ifdef Q_OS_WIN
        // Shift+; arrives as ":", so ask what's printed on the key itself
        if (!event->modifiers().testFlag(Qt::KeypadModifier) && native != 0)
        {
            const auto printed =
                ::MapVirtualKeyW(UINT(native), MAPVK_VK_TO_CHAR) & 0x7FFF;
            if (printed > 0x20)
            {
                pressed = Qt::Key(QChar(char16_t(printed)).toUpper().unicode());
            }
        }
#endif
        const QKeySequence sequence(
            QKeyCombination(event->modifiers(), pressed));
        this->end();
        if (this->onKey)
        {
            this->onKey(sequence, native);
        }
    }

    QString label_;
    bool waiting_ = false;
};

}  // namespace chatterino
