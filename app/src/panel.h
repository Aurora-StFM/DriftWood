// SPDX-License-Identifier: GPL-3.0-or-later
//
// Window helpers for QML: the part of the window that takes touches (KWin
// uses it as the keyboard's size and place; popups drawn above it don't
// block the app below), and the hidden-by-user state.

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QRect>

class Panel : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    void setWindow(QQuickWindow *window);
    bool hiddenByUser() const { return m_hidden; }
    void setHiddenByUser(bool hidden) { m_hidden = hidden; }

    Q_INVOKABLE void setInteractiveRect(qreal x, qreal y, qreal width, qreal height);
    void screenshotLater(const QString &path);

private:
    void apply();
    QPointer<QQuickWindow> m_window;
    QRect m_rect;
    bool m_hidden = false;
};
