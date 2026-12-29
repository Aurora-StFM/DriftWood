// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where typed text goes. ImSink sends it to the focused app through KWin;
// LocalSink keeps it in memory for the preview window and the tests.

#pragma once

#include <QList>
#include <QObject>
#include <QString>

class TextSink : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    // zwp_text_input_v1 values, which input-method-v1 uses.
    enum Hint : uint {
        HintAutoCompletion = 0x1,
        HintAutoCorrection = 0x2,
        HintAutoCapitalization = 0x4,
        HintLowercase = 0x8,
        HintUppercase = 0x10,
        HintHiddenText = 0x40,
        HintSensitiveData = 0x80,
        HintLatin = 0x100,
        HintMultiline = 0x200,
    };
    enum Purpose : uint {
        PurposeNormal = 0,
        PurposeAlpha,
        PurposeDigits,
        PurposeNumber,
        PurposePhone,
        PurposeUrl,
        PurposeEmail,
        PurposeName,
        PurposePassword,
        PurposeDate,
        PurposeTime,
        PurposeDatetime,
        PurposeTerminal,
    };

    virtual bool active() const = 0;
    // The text before the cursor, as far as the app has told us.
    virtual QString textBeforeCursor() const = 0;
    virtual uint hint() const = 0;
    virtual uint purpose() const = 0;
    // False when the app can't show an underlined word being typed or tell
    // us its text (apps without text-input, where KWin types fake keys).
    virtual bool supportsComposing() const = 0;

    virtual void setPreedit(const QString &text) = 0;
    // Replaces the preedit, if any.
    virtual void commit(const QString &text) = 0;
    // Deletes text, which must be exactly what is before the cursor.
    virtual void deleteBefore(const QString &text) = 0;
    // Qt::Key_Backspace, Qt::Key_Return, Qt::Key_Left, Qt::Key_Right.
    virtual void sendKey(int qtKey) = 0;
    // A key press with modifiers held, like a real keyboard (terminal mode).
    // modifiers and key are Linux key codes; keysym is the fallback when the
    // compositor offers no fake-input (then modifiers are lost); label is
    // for showing it, like "Ctrl+Shift+C".
    virtual void sendKeyCombo(const QList<int> &modifiers, int key, unsigned keysym, const QString &label) = 0;

Q_SIGNALS:
    void activeChanged();
    void surroundingTextChanged();
    void contentTypeChanged();
    // The app dropped or committed the preedit itself (the cursor moved).
    void resetRequested();
};
