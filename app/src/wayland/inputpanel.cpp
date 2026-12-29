/*
    SPDX-FileCopyrightText: 2017 Jan Arne Petersen
    SPDX-FileCopyrightText: 2026 Kristen McWilliam <kristen@kde.org>
    SPDX-FileCopyrightText: 2026 DriftWood contributors

    SPDX-License-Identifier: LGPL-2.1-only
*/

#include "inputpanel.h"

#include <QDebug>
#include <QWindow>
#include <QtWaylandClient/private/qwaylanddisplay_p.h>
#include <QtWaylandClient/private/qwaylandscreen_p.h>
#include <QtWaylandClient/private/qwaylandshellintegration_p.h>
#include <QtWaylandClient/private/qwaylandshellsurface_p.h>
#include <QtWaylandClient/private/qwaylandwindow_p.h>

#include "qwayland-input-method-unstable-v1.h"

namespace {

class InputPanelSurface : public QtWaylandClient::QWaylandShellSurface, public QtWayland::zwp_input_panel_surface_v1
{
public:
    InputPanelSurface(struct ::zwp_input_panel_surface_v1 *object, QtWaylandClient::QWaylandWindow *window)
        : QWaylandShellSurface(window)
        , QtWayland::zwp_input_panel_surface_v1(object)
    {
        window->applyConfigureWhenPossible();
    }

    ~InputPanelSurface() override
    {
        zwp_input_panel_surface_v1_destroy(object());
    }

    void applyConfigure() override
    {
        // The keyboard itself: a toplevel panel at the bottom centre of the
        // output. KWin sizes and places it from the window's input region.
        QtWaylandClient::QWaylandScreen *screen = window()->waylandScreen();
        if (!screen) {
            qWarning() << "No Wayland screen for the keyboard window";
            return;
        }
        set_toplevel(screen->output(), position_center_bottom);
        window()->display()->handleWindowActivated(window());
    }
};

class InputPanelShellIntegration : public QtWaylandClient::QWaylandShellIntegrationTemplate<InputPanelShellIntegration>,
                                   public QtWayland::zwp_input_panel_v1
{
public:
    InputPanelShellIntegration()
        : QWaylandShellIntegrationTemplate<InputPanelShellIntegration>(1)
    {
    }

    QtWaylandClient::QWaylandShellSurface *createShellSurface(QtWaylandClient::QWaylandWindow *window) override
    {
        if (!isActive()) {
            return nullptr;
        }
        return new InputPanelSurface(get_input_panel_surface(window->wlSurface()), window);
    }
};

} // namespace

bool initInputPanel(QWindow *window)
{
    if (!window) {
        return false;
    }
    window->create();
    auto waylandWindow = dynamic_cast<QtWaylandClient::QWaylandWindow *>(window->handle());
    if (!waylandWindow) {
        qWarning() << "The keyboard window isn't a Wayland window";
        return false;
    }

    static InputPanelShellIntegration *integration = nullptr;
    if (!integration) {
        integration = new InputPanelShellIntegration();
        if (!integration->initialize(waylandWindow->display())) {
            delete integration;
            integration = nullptr;
            return false;
        }
    }
    waylandWindow->setShellIntegration(integration);
    return true;
}
