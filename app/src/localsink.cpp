// SPDX-License-Identifier: GPL-3.0-or-later
#include "localsink.h"

#include <QTextBoundaryFinder>

LocalSink::LocalSink(QObject *parent)
    : TextSink(parent)
{
}

void LocalSink::setContentType(uint hint, uint purpose)
{
    m_hint = hint;
    m_purpose = purpose;
    Q_EMIT contentTypeChanged();
}

void LocalSink::clear()
{
    m_text.clear();
    m_preedit.clear();
    Q_EMIT resetRequested();
    report();
}

void LocalSink::setPreedit(const QString &text)
{
    if (!supportsComposing()) {
        return; // like an app reached through fake keys
    }
    m_preedit = text;
    Q_EMIT changed();
}

void LocalSink::commit(const QString &text)
{
    m_preedit.clear();
    m_text += text;
    report();
}

void LocalSink::deleteBefore(const QString &text)
{
    if (m_text.endsWith(text)) {
        m_text.chop(text.size());
    }
    report();
}

void LocalSink::sendKey(int qtKey)
{
    if (qtKey == Qt::Key_Backspace && !m_text.isEmpty()) {
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, m_text);
        finder.toEnd();
        const int previous = finder.toPreviousBoundary();
        m_text.truncate(previous < 0 ? 0 : previous);
    } else if (qtKey == Qt::Key_Return) {
        m_text += QLatin1Char('\n');
    }
    report();
}

void LocalSink::sendKeyCombo(const QList<int> &modifiers, int key, unsigned keysym, const QString &label)
{
    Q_UNUSED(key)
    if (modifiers.isEmpty() && keysym == 0xff08) {
        sendKey(Qt::Key_Backspace);
        return;
    }
    if (modifiers.isEmpty() && keysym == 0xff0d) {
        sendKey(Qt::Key_Return);
        return;
    }
    m_preedit.clear();
    m_text += modifiers.isEmpty() && keysym == 0xff09 ? QStringLiteral("\t") : QLatin1Char('[') + label + QLatin1Char(']');
    report();
}

void LocalSink::report()
{
    m_reported = m_previous;
    m_previous = m_text;
    Q_EMIT changed();
    Q_EMIT surroundingTextChanged();
}
