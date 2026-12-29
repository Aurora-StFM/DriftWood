// SPDX-License-Identifier: GPL-3.0-or-later
//
// Colours: Plasma's colour scheme (window, button and text colours and the
// accent), with AOSP's touches: function keys tinted with the accent, a solid
// accent Enter (the approved mockup, see README).
import QtQuick

QtObject {
    id: theme

    // --preview --theme light|dark uses Breeze's colours instead of the
    // system's, to compare with the mockup.
    property string preset: ""
    property string accentOverride: ""

    property SystemPalette palette: SystemPalette { colorGroup: SystemPalette.Active }

    readonly property color black: "#000000"
    readonly property color white: "#ffffff"

    function mix(a, b, t) {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1);
    }
    function luminance(c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

    readonly property bool usePreset: preset === "light" || preset === "dark"
    readonly property color window: usePreset ? (preset === "dark" ? "#202326" : "#eff0f1") : palette.window
    readonly property color button: usePreset ? (preset === "dark" ? "#292c30" : "#fcfcfc") : palette.button
    readonly property color text: usePreset ? (preset === "dark" ? "#fcfcfc" : "#232629") : palette.windowText
    readonly property color base: usePreset ? (preset === "dark" ? "#141618" : "#ffffff") : palette.base
    readonly property color accent: accentOverride !== "" ? accentOverride
                                    : usePreset ? "#3daee9" : palette.highlight
    readonly property bool dark: usePreset ? preset === "dark" : luminance(window) < 0.5

    readonly property color keyboardBackground: window
    readonly property color key: button
    readonly property color keyPressed: mix(button, text, dark ? 0.16 : 0.12)
    readonly property color functionKey: mix(accent, mix(window, text, 0.07), dark ? 0.82 : 0.86)
    readonly property color functionKeyPressed: mix(functionKey, text, dark ? 0.16 : 0.12)
    readonly property color action: mix(accent, black, dark ? 0.25 : 0.18)
    readonly property color actionPressed: mix(action, black, 0.2)
    readonly property color actionText: "#ffffff"
    readonly property color icon: mix(text, window, 0.12)
    readonly property color hint: mix(text, window, 0.45)
    readonly property color divider: mix(text, window, 0.8)
    readonly property color suggestionAccent: dark ? mix(accent, white, 0.35) : mix(accent, black, 0.35)
    readonly property color shadow: Qt.rgba(0, 0, 0, dark ? 0.35 : 0.12)
    readonly property color popupShadow: Qt.rgba(0, 0, 0, dark ? 0.4 : 0.18)
}
