/*
    The compositor side of the on-screen keyboard: input-method-unstable-v1,
    which KWin offers only to the keyboard it started itself.

    Adapted for DriftWood from plasma-keyboard's inputmethod_p.h (without the
    hardware keyboard grab, which DriftWood doesn't need).

    SPDX-FileCopyrightText: 2021 Aleix Pol Gonzalez <aleixpol@kde.org>
    SPDX-FileCopyrightText: 2026 DriftWood contributors

    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#pragma once

#include <QObject>
#include <QString>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>

#include <memory>

#include "qwayland-input-method-unstable-v1.h"

class InputMethodContext;

class InputMethod : public QWaylandClientExtensionTemplate<InputMethod>, public QtWayland::zwp_input_method_v1
{
    Q_OBJECT
public:
    InputMethod();
    ~InputMethod() override;

    InputMethodContext *context() const { return m_context.get(); }

Q_SIGNALS:
    // A text field got focus (context is valid) or lost it (context is null).
    void contextChanged();

private:
    void zwp_input_method_v1_activate(struct ::zwp_input_method_context_v1 *id) override;
    void zwp_input_method_v1_deactivate(struct ::zwp_input_method_context_v1 *context) override;

    std::unique_ptr<InputMethodContext> m_context;
};

class InputMethodContext : public QObject, public QtWayland::zwp_input_method_context_v1
{
    Q_OBJECT
public:
    explicit InputMethodContext(struct ::zwp_input_method_context_v1 *id);
    ~InputMethodContext() override;

    QString text;          // surrounding text
    uint32_t cursor = 0;   // byte offset into text's UTF-8
    uint32_t anchor = 0;
    uint32_t serial = 0;   // from the latest commit_state
    uint32_t hint = 0;     // zwp_text_input_v1 content_hint
    uint32_t purpose = 0;  // zwp_text_input_v1 content_purpose

Q_SIGNALS:
    void surroundingTextChanged();
    void contentTypeChanged();
    void resetRequested();

private:
    void zwp_input_method_context_v1_surrounding_text(const QString &text, uint32_t cursor, uint32_t anchor) override;
    void zwp_input_method_context_v1_reset() override;
    void zwp_input_method_context_v1_content_type(uint32_t hint, uint32_t purpose) override;
    void zwp_input_method_context_v1_commit_state(uint32_t serial) override;
};
