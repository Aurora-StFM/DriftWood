/*
    Gives a QWindow the zwp_input_panel_surface_v1 role, so KWin treats it as
    the on-screen keyboard: shown at the bottom of the screen, only for touch
    input if the user wants that, with windows moved out of its way.

    Adapted for DriftWood from plasma-keyboard's qwaylandinputpanel* files
    and inputpanelintegration.cpp.

    SPDX-FileCopyrightText: 2017 Jan Arne Petersen
    SPDX-FileCopyrightText: 2026 Kristen McWilliam <kristen@kde.org>
    SPDX-FileCopyrightText: 2026 DriftWood contributors

    SPDX-License-Identifier: LGPL-2.1-only
*/

#pragma once

class QWindow;

// Call before the window is shown. Returns false when the compositor doesn't
// offer the input panel (it isn't KWin, or KWin didn't start this keyboard).
bool initInputPanel(QWindow *window);
