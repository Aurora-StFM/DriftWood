// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "textsink.h"

class InputMethod;

class ImSink : public TextSink
{
    Q_OBJECT
public:
    explicit ImSink(QObject *parent = nullptr);
    ~ImSink() override;

    // False when the compositor didn't offer input-method-v1.
    bool available() const;

    bool active() const override;
    QString textBeforeCursor() const override;
    uint hint() const override;
    uint purpose() const override;
    bool supportsComposing() const override;
    void setPreedit(const QString &text) override;
    void commit(const QString &text) override;
    void deleteBefore(const QString &text) override;
    void sendKey(int qtKey) override;
    void sendKeyCombo(const QList<int> &modifiers, int key, unsigned keysym, const QString &label) override;

private:
    void sendKeysym(uint sym);
    InputMethod *m_im;
    class FakeInput *m_fakeInput;
};
