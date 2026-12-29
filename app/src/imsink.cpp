// SPDX-License-Identifier: GPL-3.0-or-later
#include "imsink.h"

#include "wayland/inputmethod.h"
#include "qwayland-text-input-unstable-v1.h"

#include "qwayland-fake-input.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QTimer>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <QTextBoundaryFinder>
#include <xkbcommon/xkbcommon-keysyms.h>

// KWin's fake-input: key presses as if from a real keyboard, used for
// terminal mode's modifiers and special keys. KWin offers it to the input
// method it started (adapted from plasma-keyboard's kwinfakeinput.cpp).
class FakeInput : public QWaylandClientExtensionTemplate<FakeInput>, public QtWayland::org_kde_kwin_fake_input
{
public:
    FakeInput()
        : QWaylandClientExtensionTemplate<FakeInput>(4) // keyboard_key is version 4
    {
        initialize();
    }

    bool ready()
    {
        if (!isActive()) {
            return false;
        }
        if (!m_authenticated) {
            authenticate(QStringLiteral("DriftWood"), QStringLiteral("Terminal keys from the on-screen keyboard"));
            m_authenticated = true;
        }
        return true;
    }

private:
    bool m_authenticated = false;
};

ImSink::ImSink(QObject *parent)
    : TextSink(parent)
    , m_im(new InputMethod)
    , m_fakeInput(new FakeInput)
{
    m_im->setParent(this);
    m_fakeInput->setParent(this);
    connect(m_im, &InputMethod::contextChanged, this, [this] {
        if (auto *c = m_im->context()) {
            connect(c, &InputMethodContext::surroundingTextChanged, this, &TextSink::surroundingTextChanged);
            connect(c, &InputMethodContext::contentTypeChanged, this, &TextSink::contentTypeChanged);
            connect(c, &InputMethodContext::resetRequested, this, &TextSink::resetRequested);
        }
        Q_EMIT activeChanged();
    });
}

ImSink::~ImSink() = default;

bool ImSink::available() const
{
    return m_im->isActive();
}

bool ImSink::active() const
{
    return m_im->context();
}

QString ImSink::textBeforeCursor() const
{
    auto *c = m_im->context();
    if (!c) {
        return {};
    }
    // input-method-v1 counts the cursor in bytes of UTF-8.
    return QString::fromUtf8(c->text.toUtf8().left(int(c->cursor)));
}

uint ImSink::hint() const
{
    return m_im->context() ? m_im->context()->hint : 0;
}

uint ImSink::purpose() const
{
    return m_im->context() ? m_im->context()->purpose : 0;
}

bool ImSink::supportsComposing() const
{
    // KWin sends the Latin hint, and no text, for apps it can only reach with
    // fake key presses (X11 apps, apps without text-input).
    return !(hint() & HintLatin);
}

void ImSink::setPreedit(const QString &text)
{
    auto *c = m_im->context();
    if (!c) {
        return;
    }
    if (!text.isEmpty()) {
        const int bytes = int(text.toUtf8().size());
        c->preedit_styling(0, uint32_t(bytes), QtWayland::zwp_text_input_v1::preedit_style_underline);
        c->preedit_cursor(bytes);
    }
    c->preedit_string(c->serial, text, text);
}

void ImSink::commit(const QString &text)
{
    if (auto *c = m_im->context()) {
        c->commit_string(c->serial, text);
    }
}

void ImSink::deleteBefore(const QString &text)
{
    auto *c = m_im->context();
    if (!c || text.isEmpty()) {
        return;
    }
    if (supportsComposing()) {
        const int bytes = int(text.toUtf8().size());
        c->delete_surrounding_text(-bytes, uint32_t(bytes));
        return;
    }
    // Fake keys: one Backspace per character as the user sees it.
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    int count = 0;
    while (finder.toNextBoundary() != -1) {
        ++count;
    }
    for (int i = 0; i < count; ++i) {
        sendKey(Qt::Key_Backspace);
    }
}

void ImSink::sendKey(int qtKey)
{
    switch (qtKey) {
    case Qt::Key_Backspace: sendKeysym(XKB_KEY_BackSpace); break;
    case Qt::Key_Return: sendKeysym(XKB_KEY_Return); break;
    case Qt::Key_Left: sendKeysym(XKB_KEY_Left); break;
    case Qt::Key_Right: sendKeysym(XKB_KEY_Right); break;
    default: break;
    }
}

void ImSink::sendKeyCombo(const QList<int> &modifiers, int key, unsigned keysym, const QString &label)
{
    if (m_fakeInput->ready()) {
        for (int m : modifiers) {
            m_fakeInput->keyboard_key(uint32_t(m), 1);
        }
        m_fakeInput->keyboard_key(uint32_t(key), 1);
        m_fakeInput->keyboard_key(uint32_t(key), 0);
        if (modifiers.isEmpty()) {
            return;
        }
        // Let the app see the key while the modifiers are still down
        // (plasma-keyboard found releasing them at once can lose them).
        QTimer::singleShot(20, this, [this, modifiers] {
            for (auto it = modifiers.crbegin(); it != modifiers.crend(); ++it) {
                m_fakeInput->keyboard_key(uint32_t(*it), 0);
            }
        });
        return;
    }
    if (!modifiers.isEmpty()) {
        qWarning() << "DriftWood: no fake-input from the compositor, can't send" << label;
        return;
    }
    if (keysym) {
        sendKeysym(keysym);
    }
}

void ImSink::sendKeysym(uint sym)
{
    auto *c = m_im->context();
    if (!c) {
        return;
    }
    static QElapsedTimer clock;
    if (!clock.isValid()) {
        clock.start();
    }
    const uint32_t time = uint32_t(clock.elapsed());
    c->keysym(c->serial, time, sym, 1, 0); // pressed
    c->keysym(c->serial, time, sym, 0, 0); // released
}
