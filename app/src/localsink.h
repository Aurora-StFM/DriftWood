// SPDX-License-Identifier: GPL-3.0-or-later
//
// An in-memory text field: the preview window shows it, and the tests check
// what the keyboard typed. It behaves like an app with text-input: it keeps
// the preedit apart and reports its text back after each change.

#pragma once

#include "textsink.h"

class LocalSink : public TextSink
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(QString preedit READ preedit NOTIFY changed)
public:
    explicit LocalSink(QObject *parent = nullptr);

    QString text() const { return m_text; }
    QString preedit() const { return m_preedit; }
    // For tests: pretend to be a different kind of field.
    void setContentType(uint hint, uint purpose);
    Q_INVOKABLE void clear();
    // For tests: report the text as it was one edit ago, like apps that
    // answer before they have applied the keyboard's latest change.
    void setReportLag(bool lag) { m_lag = lag; }

    bool active() const override { return true; }
    QString textBeforeCursor() const override { return m_lag ? m_reported : m_text; }
    uint hint() const override { return m_hint; }
    uint purpose() const override { return m_purpose; }
    bool supportsComposing() const override { return !(m_hint & HintLatin); }
    void setPreedit(const QString &text) override;
    void commit(const QString &text) override;
    void deleteBefore(const QString &text) override;
    void sendKey(int qtKey) override;
    // Shown as [Ctrl+C] in the test field; plain Backspace, Enter and Tab act.
    void sendKeyCombo(const QList<int> &modifiers, int key, unsigned keysym, const QString &label) override;

Q_SIGNALS:
    void changed();

private:
    void report();
    QString m_text;
    QString m_preedit;
    uint m_hint = 0;
    uint m_purpose = 0;
    bool m_lag = false;
    QString m_reported;
    QString m_previous;
};
