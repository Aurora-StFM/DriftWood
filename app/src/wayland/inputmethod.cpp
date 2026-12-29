/*
    SPDX-FileCopyrightText: 2021 Aleix Pol Gonzalez <aleixpol@kde.org>
    SPDX-FileCopyrightText: 2026 DriftWood contributors

    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include "inputmethod.h"

#include <QCoreApplication>
#include <QDebug>

InputMethod::InputMethod()
    : QWaylandClientExtensionTemplate<InputMethod>(1)
{
    // Losing the global means the compositor went away or replaced us.
    connect(this, &InputMethod::activeChanged, this, [this] {
        if (!isActive()) {
            qWarning() << "The compositor withdrew input-method-v1; exiting.";
            QCoreApplication::quit();
        }
    }, Qt::QueuedConnection);
}

InputMethod::~InputMethod() = default;

void InputMethod::zwp_input_method_v1_activate(struct ::zwp_input_method_context_v1 *id)
{
    m_context = std::make_unique<InputMethodContext>(id);
    Q_EMIT contextChanged();
}

void InputMethod::zwp_input_method_v1_deactivate(struct ::zwp_input_method_context_v1 *context)
{
    if (m_context && m_context->object() == context) {
        m_context.reset();
        Q_EMIT contextChanged();
    }
}

InputMethodContext::InputMethodContext(struct ::zwp_input_method_context_v1 *id)
    : QtWayland::zwp_input_method_context_v1(id)
{
}

InputMethodContext::~InputMethodContext()
{
    destroy();
}

void InputMethodContext::zwp_input_method_context_v1_surrounding_text(const QString &t, uint32_t c, uint32_t a)
{
    text = t;
    cursor = c;
    anchor = a;
    Q_EMIT surroundingTextChanged();
}

void InputMethodContext::zwp_input_method_context_v1_reset()
{
    Q_EMIT resetRequested();
}

void InputMethodContext::zwp_input_method_context_v1_content_type(uint32_t h, uint32_t p)
{
    hint = h;
    purpose = p;
    Q_EMIT contentTypeChanged();
}

void InputMethodContext::zwp_input_method_context_v1_commit_state(uint32_t s)
{
    serial = s;
}
