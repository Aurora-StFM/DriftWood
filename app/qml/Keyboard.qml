// SPDX-License-Identifier: GPL-3.0-or-later
//
// The keyboard: suggestion strip on top, four rows of keys below, laid out
// in key units like AOSP's tablet keyboard. One touch area handles all
// keys, so a touch between keys goes to the nearest one, a finger can slide
// to another key before lifting, and a long press opens the accent popup.
import QtQuick

import "layouts.js" as Layouts
import "icons.js" as Icons

Rectangle {
    id: keyboard

    property real s: 1
    property real keyHeight: 66
    property Theme theme
    property Item popupLayer

    readonly property real padX: Math.round(10 * s)
    readonly property real stripHeight: Math.round(52 * s)
    readonly property real rowGap: Math.round(9 * s)
    readonly property real keyGap: Math.round(8 * s)
    // A chin below the bottom row, so thumbs don't type at the screen edge.
    readonly property real padBottom: Math.round(28 * s)
    readonly property real radius8: Math.round(8 * s)

    property var keys: []
    property int pressedIndex: -1
    property bool settingsOpen: false
    property var repeatAction: () => {}
    // Split in two halves at the screen edges, when the keyboard is wide
    // (landscape on a tablet).
    readonly property bool terminal: controller.page === "terminal"
    readonly property bool splitMode: controller.splitKeyboard && width >= 1000 * s && !terminal
    // Terminal mode has six shorter rows.
    readonly property int rowCount: terminal ? 6 : 4
    readonly property real rowHeight: terminal ? Math.round(52 * s) : keyHeight
    readonly property real rowSpacing: terminal ? Math.round(6 * s) : rowGap
    // Each half takes this share of the width.
    readonly property real splitShare: 0.4

    color: theme.keyboardBackground
    height: stripHeight + rowCount * rowHeight + (rowCount - 1) * rowSpacing + padBottom

    // ------------------------------------------------------------ layout

    function keyWidth(k, unit) {
        return Math.max(0, k.u * unit + (k.u - 1) * keyGap);
    }

    function place(list, row, r, x, unit, stretchTo) {
        for (let i = 0; i < row.length; ++i) {
            const k = row[i];
            // In a full-width row the last key reaches the right edge exactly.
            const w = stretchTo !== undefined && i === row.length - 1 ? stretchTo - x : keyWidth(k, unit);
            if (k.t !== "gap") {
                list.push(Object.assign({}, k, { x: x, y: r * (rowHeight + rowSpacing), w: w, h: rowHeight }));
            }
            x += w + keyGap;
        }
    }

    function rowWidth(row, unit) {
        let w = (row.length - 1) * keyGap;
        for (const k of row) w += keyWidth(k, unit);
        return w;
    }

    function relayout() {
        if (width <= 0) {
            return;
        }
        const split = splitMode;
        const rows = Layouts.rows(controller.page, controller.layout, split);
        const available = width - 2 * padX;
        const list = [];

        if (split) {
            // The same key size in both halves, set by the widest half; the
            // left half starts at the left edge, the right half ends at the
            // right edge.
            const half = available * splitShare;
            let unit = Infinity;
            for (const row of rows) {
                for (const side of [row.left, row.right]) {
                    let units = 0;
                    for (const k of side) units += k.u;
                    unit = Math.min(unit, (half - (side.length - 1) * keyGap) / units);
                }
            }
            for (let r = 0; r < rows.length; ++r) {
                place(list, rows[r].left, r, padX, unit);
                place(list, rows[r].right, r, padX + available - rowWidth(rows[r].right, unit), unit);
            }
        } else if (terminal) {
            // Every row is 18.5 units; widths include the gaps they cover,
            // so the columns line up like on a real keyboard.
            const units = 18.5;
            const unit = (available - (units - 1) * keyGap) / units;
            for (let r = 0; r < rows.length; ++r) {
                place(list, rows[r], r, padX, unit);
            }
        } else {
            const first = rows[0];
            let units = 0;
            for (const k of first) units += k.u;
            const unit = (available - (first.length - 1) * keyGap) / units;
            for (let r = 0; r < rows.length; ++r) {
                place(list, rows[r], r, padX, unit, padX + available);
            }
        }
        keys = list;

        if (controller.page === "letters") {
            const letters = [];
            for (const k of list) {
                if (k.t === "char") letters.push({ c: k.c, x: k.x, y: k.y, w: k.w, h: k.h });
            }
            controller.setKeys(letters, Math.round(width), Math.round(keysArea.height));
        }
    }

    onSplitModeChanged: relayout()
    onRowHeightChanged: relayout()
    onWidthChanged: relayout()
    onKeyHeightChanged: relayout()
    Component.onCompleted: relayout()
    Connections {
        target: controller
        function onPageChanged() { keyboard.relayout(); }
        function onLanguageChanged() { keyboard.relayout(); }
        function onActiveChanged() { keyboard.settingsOpen = false; }
    }

    function shifted(c) {
        if (controller.shiftState === 0 || controller.page !== "letters") return c;
        const upper = c.toUpperCase();
        return upper.length === c.length ? upper : c;
    }

    // A terminal key's label: the letter in caps with shift or caps lock.
    function terminalLabel(k) {
        if (controller.shiftState > 0 && k.s && k.s.toLowerCase() === k.c) return k.s;
        return k.c;
    }

    function keyAt(x, y) {
        let best = -1, bestDistance = Infinity;
        for (let i = 0; i < keys.length; ++i) {
            const k = keys[i];
            const dx = Math.max(k.x - x, 0, x - (k.x + k.w));
            const dy = Math.max(k.y - y, 0, y - (k.y + k.h));
            const d = dx * dx + dy * dy;
            if (d < bestDistance) {
                bestDistance = d;
                best = i;
            }
        }
        // In split mode, a touch in the empty middle types nothing.
        if (splitMode && bestDistance > Math.pow(keyHeight * 0.6, 2)) {
            return -1;
        }
        return best;
    }

    // ------------------------------------------------------------ suggestion strip

    Item {
        id: strip
        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: padX; rightMargin: padX }
        height: stripHeight

        StripButton {
            id: settingsButton
            anchors.left: parent.left
            icon: keyboard.settingsOpen ? "close" : "settings"
            onClicked: keyboard.settingsOpen = !keyboard.settingsOpen
        }

        Row {
            anchors { left: settingsButton.right; right: languageButton.left; verticalCenter: parent.verticalCenter }
            visible: controller.suggestionsEnabled && !keyboard.settingsOpen && !keyboard.terminal
            Repeater {
                model: 3
                Item {
                    required property int index
                    width: parent.width / 3
                    height: Math.round(44 * keyboard.s)
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: Math.round(2 * keyboard.s)
                        radius: keyboard.radius8
                        color: theme.keyPressed
                        opacity: slotArea.pressed && label.text !== "" ? 0.6 : 0
                    }
                    Text {
                        id: label
                        anchors.fill: parent
                        anchors.leftMargin: Math.round(8 * keyboard.s)
                        anchors.rightMargin: Math.round(8 * keyboard.s)
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        text: controller.suggestions[index] || ""
                        font.pixelSize: Math.round(18 * keyboard.s)
                        font.bold: index === 1 && controller.composing
                        color: index === 1 && controller.autoCorrectPending ? theme.suggestionAccent : theme.text
                    }
                    Rectangle {
                        visible: index > 0
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: 1
                        height: Math.round(26 * keyboard.s)
                        color: theme.divider
                    }
                    MouseArea {
                        id: slotArea
                        anchors.fill: parent
                        onClicked: controller.pickSuggestion(index)
                    }
                }
            }
        }

        Text {
            anchors.centerIn: parent
            visible: keyboard.settingsOpen
            text: "DriftWood"
            font.pixelSize: Math.round(18 * keyboard.s)
            font.bold: true
            color: theme.text
        }

        Text {
            anchors.centerIn: parent
            visible: keyboard.terminal && !keyboard.settingsOpen
            text: qsTr("Terminal")
            font.pixelSize: Math.round(16 * keyboard.s)
            color: theme.hint
        }

        StripButton {
            id: languageButton
            anchors.right: terminalButton.left
            icon: "language"
            visible: controller.languages.length > 1 && !keyboard.terminal
            width: visible ? Math.round(52 * keyboard.s) : 0
            onClicked: controller.nextLanguage()
        }

        StripButton {
            id: terminalButton
            anchors.right: parent.right
            icon: "terminal"
            highlighted: keyboard.terminal
            onClicked: controller.toggleTerminal()
        }
    }

    component StripButton: Item {
        id: button
        property string icon
        property bool highlighted: false
        signal clicked
        width: Math.round(52 * keyboard.s)
        height: Math.round(44 * keyboard.s)
        anchors.verticalCenter: parent.verticalCenter
        Rectangle {
            anchors.fill: parent
            radius: keyboard.radius8
            color: button.highlighted ? theme.action : theme.keyPressed
            opacity: button.highlighted ? 1 : buttonArea.pressed ? 0.6 : 0
        }
        Image {
            anchors.centerIn: parent
            width: Math.round(22 * keyboard.s)
            height: width
            sourceSize: Qt.size(width * 2, height * 2)
            source: Icons.url(button.icon, button.highlighted ? theme.actionText : theme.icon)
        }
        MouseArea {
            id: buttonArea
            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    // ------------------------------------------------------------ keys

    Item {
        id: keysArea
        anchors { left: parent.left; right: parent.right; top: strip.bottom }
        height: rowCount * rowHeight + (rowCount - 1) * rowSpacing

        Repeater {
            model: keyboard.keys
            Item {
                id: keyItem
                required property var modelData
                required property int index
                readonly property var k: modelData
                readonly property bool pressed: index === keyboard.pressedIndex
                readonly property bool isEnter: k.t === "enter" || (k.t === "tkey" && k.name === "Enter")
                readonly property bool isFunction: ["backspace", "shift", "page", "emoji", "hide", "lang", "mod", "caps"].indexOf(k.t) >= 0
                                                   || (k.t === "tkey" && k.name !== "Space" && k.name !== "Enter")
                // Sticky modifiers and caps lock: tinted when on for the next
                // key, solid when locked.
                readonly property int modState: k.t === "mod" ? (k.name === "ctrl" ? controller.ctrlState
                                                                : k.name === "alt" ? controller.altState : controller.metaState)
                                              : k.t === "caps" ? (controller.shiftState === 2 ? 2 : 0) : 0
                x: k.x
                y: k.y
                width: k.w
                height: k.h

                Rectangle { // AOSP-like soft edge under the key
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: -1
                    radius: keyboard.radius8
                    color: theme.shadow
                }
                Rectangle {
                    anchors.fill: parent
                    radius: keyboard.radius8
                    color: keyItem.isEnter || keyItem.modState === 2 ? (keyItem.pressed ? theme.actionPressed : theme.action)
                         : keyItem.modState === 1 ? theme.mix(theme.action, theme.functionKey, 0.55)
                         : keyItem.isFunction ? (keyItem.pressed ? theme.functionKeyPressed : theme.functionKey)
                         : (keyItem.pressed ? theme.keyPressed : theme.key)
                }
                Text {
                    anchors.centerIn: parent
                    visible: text !== ""
                    text: k.t === "char" ? keyboard.shifted(k.c)
                        : k.t === "tchar" ? keyboard.terminalLabel(k)
                        : k.t === "page" || k.t === "mod" || k.t === "tkey" ? (k.label || "")
                        : k.t === "caps" ? "Caps"
                        : k.t === "space" && controller.page === "letters" ? controller.languageName
                        : ""
                    color: keyItem.modState > 0 ? theme.actionText : theme.text
                    font.pixelSize: Math.round((k.t === "space" ? 15 : k.t === "page" ? 17
                                                : k.t === "tchar" ? 20 : keyboard.terminal ? 14 : 26) * keyboard.s)
                    font.weight: k.t === "page" || k.t === "mod" || k.t === "tkey" || k.t === "caps" ? Font.Medium : Font.Normal
                }
                Text { // the shifted character, like on a real keyboard
                    anchors { top: parent.top; left: parent.left; topMargin: Math.round(3 * keyboard.s); leftMargin: Math.round(7 * keyboard.s) }
                    visible: k.t === "tchar" && !!k.s && k.s.toLowerCase() !== k.c
                    text: k.s || ""
                    color: theme.hint
                    font.pixelSize: Math.round(12 * keyboard.s)
                }
                Text {
                    anchors { top: parent.top; right: parent.right; topMargin: Math.round(4 * keyboard.s); rightMargin: Math.round(8 * keyboard.s) }
                    visible: !!k.hint && controller.page === "letters"
                    text: k.hint || ""
                    color: theme.hint
                    font.pixelSize: Math.round(12 * keyboard.s)
                }
                Image {
                    anchors.centerIn: parent
                    readonly property string name: k.t === "backspace" || k.name === "Backspace" ? "backspace"
                        : k.name === "Enter" ? "enter"
                        : k.name === "Up" ? "up" : k.name === "Down" ? "down"
                        : k.name === "Left" ? "left" : k.name === "Right" ? "right"
                        : k.t === "shift" ? (controller.shiftState === 2 ? "shiftLock" : controller.shiftState === 1 ? "shiftOn" : "shift")
                        : k.t === "enter" ? "enter"
                        : k.t === "emoji" ? "emoji"
                        : k.t === "hide" ? "hide"
                        : k.t === "lang" ? "language" : ""
                    visible: name !== ""
                    width: Math.round((keyboard.terminal ? 22 : 26) * keyboard.s)
                    height: width
                    sourceSize: Qt.size(width * 2, height * 2)
                    source: name !== "" ? Icons.url(name, keyItem.isEnter ? theme.actionText : theme.text) : ""
                }
            }
        }

        MultiPointTouchArea {
            id: touch
            anchors.fill: parent
            mouseEnabled: true
            maximumTouchPoints: 5

            // The finger on a key that hasn't typed yet.
            property var current: null

            onPressed: (points) => { for (const p of points) keyboard.press(p); }
            onUpdated: (points) => { for (const p of points) keyboard.move(p); }
            onReleased: (points) => { for (const p of points) keyboard.release(p); }
            onCanceled: (points) => keyboard.cancel()
        }

        Timer {
            id: longPress
            interval: 350
            onTriggered: keyboard.longPressed()
        }
        Timer {
            id: repeatDelay
            interval: 400
            onTriggered: repeat.start()
        }
        Timer {
            id: repeat
            interval: 50
            repeat: true
            onTriggered: keyboard.repeatAction()
        }
    }

    // ------------------------------------------------------------ touch handling

    function press(p) {
        // Fast typing: a new finger lands before the last one lifted.
        const c = touch.current;
        if (c && !c.fired && !c.popup) {
            fire(c);
        }
        stopTimers();
        const index = keyAt(p.x, p.y);
        if (index < 0) {
            touch.current = null;
            return;
        }
        touch.current = { id: p.pointId, index: index, x: p.x, y: p.y, fired: false, popup: false };
        pressedIndex = index;
        const k = keys[index];
        if (k.t === "backspace" || (k.t === "tkey" && k.repeat)) {
            // Repeating keys act on press, then again while held.
            repeatAction = k.t === "backspace" ? () => controller.backspace() : () => controller.terminalKey(k.name);
            repeatAction();
            touch.current.fired = true;
            repeatDelay.start();
        } else if (k.t === "shift") {
            controller.pressShift();
            touch.current.fired = true;
        } else if (k.t === "mod") {
            controller.pressModifier(k.name);
            touch.current.fired = true;
        } else if (k.t === "caps") {
            controller.toggleCapsLock();
            touch.current.fired = true;
        } else {
            longPress.start();
        }
        showPreview(k);
    }

    function move(p) {
        const c = touch.current;
        if (!c || c.id !== p.pointId) return;
        c.x = p.x;
        c.y = p.y;
        if (c.popup) {
            accentPopup.select(keysArea.mapToItem(accentPopup, p.x, p.y).x);
            return;
        }
        if (c.fired) return;
        const index = keyAt(p.x, p.y);
        if (index !== c.index) { // slid to another key
            c.index = index;
            pressedIndex = index;
            showPreview(keys[index]);
            longPress.restart();
        }
    }

    function release(p) {
        const c = touch.current;
        if (!c || c.id !== p.pointId) return;
        stopTimers();
        if (c.popup) {
            const chosen = accentPopup.chosen();
            if (chosen !== "") controller.typeChar(chosen);
        } else if (!c.fired) {
            fire(c);
        }
        finish();
    }

    function cancel() {
        stopTimers();
        finish();
    }

    function finish() {
        touch.current = null;
        pressedIndex = -1;
        preview.visible = false;
        accentPopup.visible = false;
    }

    function stopTimers() {
        longPress.stop();
        repeatDelay.stop();
        repeat.stop();
    }

    function fire(c) {
        const k = keys[c.index];
        c.fired = true;
        switch (k.t) {
        case "char":
            if (controller.page === "letters") controller.typeChar(k.c, c.x, c.y);
            else controller.typeChar(k.c);
            break;
        case "tchar": controller.terminalChar(k.c, k.s); break;
        case "tkey": controller.terminalKey(k.name); break;
        case "space": controller.space(); break;
        case "enter": controller.enter(); break;
        case "page": controller.page = k.to; break;
        case "emoji": controller.page = "emoji"; break;
        case "hide": controller.hide(); break;
        case "lang": controller.nextLanguage(); break;
        }
        preview.visible = false;
    }

    function longPressed() {
        const c = touch.current;
        if (!c || c.fired) return;
        const k = keys[c.index];
        if (k.t === "space" && controller.languages.length > 1) {
            controller.nextLanguage();
            c.fired = true;
            return;
        }
        if (k.t !== "char") return;
        const alternatives = Layouts.alternatives(k.c, controller.layout);
        if (alternatives.length === 0) return;
        c.popup = true;
        preview.visible = false;
        accentPopup.open(k, alternatives.map(shifted));
    }

    function showPreview(k) {
        if (!k || (k.t !== "char" && k.t !== "tchar")) {
            preview.visible = false;
            return;
        }
        const w = k.w + Math.round(16 * s);
        const h = Math.round(128 * s);
        const pos = keysArea.mapToItem(popupLayer, k.x - Math.round(8 * s), k.y + k.h - h);
        preview.x = Math.max(0, Math.min(popupLayer.width - w, pos.x));
        preview.y = pos.y;
        preview.width = w;
        preview.height = h;
        preview.label = k.t === "tchar" ? terminalLabel(k) : shifted(k.c);
        preview.visible = true;
    }

    // ------------------------------------------------------------ popups

    Rectangle {
        id: preview
        property string label
        parent: keyboard.popupLayer
        visible: false
        radius: Math.round(10 * keyboard.s)
        color: theme.key
        Rectangle { // shadow
            z: -1
            anchors.fill: parent
            anchors.margins: -Math.round(2 * keyboard.s)
            anchors.topMargin: Math.round(2 * keyboard.s)
            radius: parent.radius + Math.round(2 * keyboard.s)
            color: theme.popupShadow
            opacity: 0.6
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: Math.round(14 * keyboard.s)
            text: preview.label
            color: theme.text
            font.pixelSize: Math.round(44 * keyboard.s)
        }
    }

    Rectangle {
        id: accentPopup
        parent: keyboard.popupLayer
        visible: false
        property var items: []
        property int selected: 0
        readonly property real cell: Math.round(60 * keyboard.s)
        readonly property real gap: Math.round(4 * keyboard.s)
        readonly property real pad: Math.round(6 * keyboard.s)
        width: items.length * cell + (items.length - 1) * gap + 2 * pad
        height: cell + 2 * pad
        radius: Math.round(12 * keyboard.s)
        color: theme.key

        function open(k, list) {
            items = list;
            selected = 0;
            const keyCentre = keysArea.mapToItem(popupLayer, k.x + k.w / 2, k.y);
            // The first item sits above the finger, like AOSP.
            x = Math.max(0, Math.min(popupLayer.width - width, keyCentre.x - pad - cell / 2));
            y = keyCentre.y - Math.round(84 * keyboard.s);
            visible = true;
        }
        function select(px) {
            const i = Math.floor((px - pad + gap / 2) / (cell + gap));
            selected = Math.max(0, Math.min(items.length - 1, i));
        }
        function chosen() {
            return items.length > 0 ? items[selected] : "";
        }

        Rectangle { // shadow
            z: -1
            anchors.fill: parent
            anchors.margins: -Math.round(2 * keyboard.s)
            anchors.topMargin: Math.round(2 * keyboard.s)
            radius: parent.radius + Math.round(2 * keyboard.s)
            color: theme.popupShadow
            opacity: 0.6
        }
        Row {
            x: accentPopup.pad
            y: accentPopup.pad
            spacing: accentPopup.gap
            Repeater {
                model: accentPopup.items
                Rectangle {
                    required property string modelData
                    required property int index
                    width: accentPopup.cell
                    height: accentPopup.cell
                    radius: keyboard.radius8
                    color: index === accentPopup.selected ? theme.action : "transparent"
                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        font.pixelSize: Math.round(26 * keyboard.s)
                        color: index === accentPopup.selected ? theme.actionText : theme.text
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------ settings

    Rectangle {
        anchors.fill: keysArea
        visible: keyboard.settingsOpen
        color: theme.keyboardBackground

        MouseArea { anchors.fill: parent } // keep touches off the keys

        Flow {
            anchors.fill: parent
            anchors.leftMargin: padX
            anchors.rightMargin: padX
            spacing: keyGap

            Repeater {
                model: [
                    { label: qsTr("Autocorrect"), on: controller.autoCorrect, toggle: () => controller.autoCorrect = !controller.autoCorrect },
                    { label: qsTr("Capitalize sentences"), on: controller.autoCapitalize, toggle: () => controller.autoCapitalize = !controller.autoCapitalize },
                    { label: qsTr("Suggestions"), on: controller.showSuggestions, toggle: () => controller.showSuggestions = !controller.showSuggestions },
                    { label: qsTr("Double space types a period"), on: controller.doubleSpacePeriod, toggle: () => controller.doubleSpacePeriod = !controller.doubleSpacePeriod },
                    { label: qsTr("Type in all languages at once"), on: controller.multilingual, toggle: () => controller.multilingual = !controller.multilingual },
                    { label: qsTr("Split in landscape"), on: controller.splitKeyboard, toggle: () => controller.splitKeyboard = !controller.splitKeyboard },
                    { label: qsTr("Terminal keys in terminals"), on: controller.autoTerminal, toggle: () => controller.autoTerminal = !controller.autoTerminal },
                ].concat(controller.availableLanguages.map((l) => ({
                    label: l.name,
                    on: controller.languages.indexOf(l.code) >= 0,
                    toggle: () => {
                        const list = controller.languages.slice();
                        const i = list.indexOf(l.code);
                        if (i >= 0) list.splice(i, 1); else list.push(l.code);
                        controller.languages = list; // ignored if it would leave none
                    },
                })))
                Rectangle {
                    required property var modelData
                    width: chipLabel.implicitWidth + Math.round(40 * keyboard.s)
                    height: keyboard.keyHeight
                    radius: keyboard.radius8
                    color: modelData.on ? theme.action : theme.functionKey
                    Text {
                        id: chipLabel
                        anchors.centerIn: parent
                        text: (modelData.on ? "✓  " : "") + modelData.label
                        color: modelData.on ? theme.actionText : theme.text
                        font.pixelSize: Math.round(17 * keyboard.s)
                        font.weight: Font.Medium
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: modelData.toggle()
                    }
                }
            }
        }
    }
}
