// SPDX-License-Identifier: GPL-3.0-or-later
//
// The keyboard window. As KWin's input panel it spans the screen width; the
// keyboard sits at the bottom and only it takes touches (panel.setInteractiveRect),
// so key previews and accent popups can be drawn above it. With --preview it
// is a normal window with a pretend text field.
import QtQuick
import QtQuick.Window

import "layouts.js" as Layouts

Window {
    id: root

    readonly property bool panelMode: !previewMode
    readonly property real keyHeight: panelMode
        ? Math.max(44, Math.min(80, Math.round(Math.min(Screen.width, Screen.height) * 0.068)))
        : 66
    readonly property real s: keyHeight / 66
    readonly property real headroom: Math.round(100 * s)

    title: "DriftWood"
    color: panelMode ? "transparent" : theme.base
    flags: panelMode ? Qt.FramelessWindowHint : Qt.Window
    width: panelMode ? Screen.width : (previewWidth > 0 ? previewWidth : 1440)
    height: panelMode ? keyboard.height + headroom : 600
    visible: false

    Theme {
        id: theme
        preset: previewTheme
        accentOverride: previewAccent
    }

    // Pretend text field for --preview.
    Rectangle {
        visible: previewMode
        anchors {
            left: parent.left
            right: parent.right
            bottom: keyboard.top
            margins: Math.round(32 * root.s)
            bottomMargin: Math.round(20 * root.s)
        }
        height: Math.max(Math.round(48 * root.s), field.implicitHeight + Math.round(24 * root.s))
        radius: Math.round(10 * root.s)
        color: theme.base
        border.color: theme.accent
        border.width: 1

        function escapeHtml(t) {
            return t.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/\n/g, "<br>");
        }

        Text {
            id: field
            anchors {
                left: parent.left
                right: parent.right
                verticalCenter: parent.verticalCenter
                leftMargin: Math.round(16 * root.s)
                rightMargin: Math.round(16 * root.s)
            }
            textFormat: Text.RichText
            wrapMode: Text.Wrap
            color: theme.text
            font.pixelSize: Math.round(17 * root.s)
            text: textField ? parent.escapeHtml(textField.text) + "<u>" + parent.escapeHtml(textField.preedit)
                              + "</u><font color=\"" + theme.accent + "\">|</font>" : ""
        }
    }

    Keyboard {
        id: keyboard
        anchors.bottom: parent.bottom
        width: parent.width
        s: root.s
        keyHeight: root.keyHeight
        theme: theme
        popupLayer: popupLayer
        onYChanged: root.updateInteractiveRect()
        onHeightChanged: root.updateInteractiveRect()
    }

    // Key preview and long-press popups, above everything.
    Item {
        id: popupLayer
        anchors.fill: parent
        z: 10
    }

    function updateInteractiveRect() {
        panel.setInteractiveRect(keyboard.x, keyboard.y, keyboard.width, keyboard.height);
    }
    onWidthChanged: updateInteractiveRect()
    onHeightChanged: updateInteractiveRect()
    Component.onCompleted: updateInteractiveRect()
}
