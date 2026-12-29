// SPDX-License-Identifier: GPL-3.0-or-later
#include "imsink.h"

#include "wayland/inputmethod.h"
#include "qwayland-text-input-unstable-v1.h"

#include <QElapsedTimer>
#include <QTextBoundaryFinder>
#include <xkbcommon/xkbcommon-keysyms.h>

ImSink::ImSink(QObject *parent)
    : TextSink(parent)
    , m_im(new InputMethod)
{
    m_im->setParent(this);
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
