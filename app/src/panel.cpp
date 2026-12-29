// SPDX-License-Identifier: GPL-3.0-or-later
#include "panel.h"

#include <QCoreApplication>
#include <QImage>
#include <QRegion>
#include <QTimer>

void Panel::setWindow(QQuickWindow *window)
{
    m_window = window;
    apply();
}

void Panel::setInteractiveRect(qreal x, qreal y, qreal width, qreal height)
{
    const QRect rect = QRectF(x, y, width, height).toAlignedRect();
    if (rect != m_rect) {
        m_rect = rect;
        apply();
    }
}

void Panel::apply()
{
    // On Wayland the mask becomes the surface's input region.
    if (m_window && !m_rect.isEmpty() && m_window->property("panelMode").toBool()) {
        m_window->setMask(QRegion(m_rect));
    }
}

void Panel::screenshotLater(const QString &path)
{
    QTimer::singleShot(1500, this, [this, path] {
        if (m_window) {
            m_window->grabWindow().save(path);
        }
        QCoreApplication::quit();
    });
}
