// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

Window {
    id: window
    required property var monitor
    property string page: "overview" // overview, apps or processes
    readonly property bool filled: visibility === Window.Maximized || visibility === Window.FullScreen
    readonly property bool compact: width < Theme.px(760) // the pages are at the top, without a sidebar
    readonly property int sideWidth: compact ? 0 : Theme.px(200)
    readonly property bool sheetOpen: [ask, preferences, picker].some(s => s.open)
    readonly property var pages: [{ id: "overview", name: qsTr("Overview"), glyph: "speed" }, { id: "apps", name: qsTr("Apps"), glyph: "apps" }, { id: "processes", name: qsTr("Processes"), glyph: "list" }]
    readonly property Item sight: page === "overview" ? overview : page === "apps" ? apps : processes

    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    title: "Monitor"
    visible: true
    width: 1080
    height: 720
    minimumWidth: Math.max(380, Theme.px(380))
    minimumHeight: Math.max(480, Math.min(Theme.px(480), Screen.desktopAvailableHeight * 0.9))

    function go(page) {
        if (page === window.page)
            return;
        window.page = page;
        turn.restart();
        if (page !== "overview")
            sight.item.list.forceActiveFocus();
    }
    function show(page, key) {
        go(page);
        sight.item.look(key);
    }
    function search() {
        if (page === "overview")
            go("apps");
        sight.item.opened = sight.item.split ? sight.item.opened : "";
        sight.item.finder.input.forceActiveFocus();
    }
    function pick(items, current, at, done) { picker.show(items, current, done, at); }
    function end(item, force) {
        const it = monitor.info(item.key);
        if (it.name === undefined)
            return note.show(qsTr("It had already ended."), "info");
        if (!it.mine)
            return note.show(it.app ? qsTr("Not an app. Its processes can be ended one by one.") : it.kernel ? qsTr("Part of Linux itself.") : qsTr("Of another user, so it can't be ended from here."), "error");
        const name = Say.group(it);
        const text = (force ? qsTr("It ends at once, and what isn't saved is lost.") : qsTr("It is asked to close. What isn't saved may be lost.")) + (it.count > 1 ? " " + qsTr("It has %1 processes, and all of them end.").arg(it.count) : "");
        ask.show(force ? qsTr("Force %1 to end?").arg(name) : qsTr("End %1?").arg(name), text, it.vital ? qsTr("Your session needs it: the screen, or everything that is open, can go with it.") : "", force ? qsTr("Force end") : qsTr("End"), () => {
            const wrong = monitor.end(item.key, force);
            if (wrong)
                note.show(wrong, "error");
        });
    }
    function menu(item, at) {
        const all = [{ name: qsTr("Details"), symbol: "Enter", glyph: "info", act: () => { sight.item.opened = item.key; } },
            { name: qsTr("Copy the name"), glyph: "content-copy", act: () => { clip.text = Say.group(item); clip.selectAll(); clip.copy(); } },
            { name: qsTr("End"), symbol: "Del", glyph: "stop-circle", off: !item.mine, danger: true, line: true, act: () => end(item, false) },
            { name: qsTr("Force end"), symbol: "Shift+Del", glyph: "dangerous", off: !item.mine, danger: true, act: () => end(item, true) }];
        picker.show(all, -1, i => all[i].act(), at);
    }
    function endCurrent(force) {
        const key = sight.item.current();
        if (key)
            end({ key: key }, force);
    }

    Binding { target: window.monitor; property: "watched"; value: eye.open }
    Connections {
        target: window.monitor
        function onEnded(name) { note.show(qsTr("%1 ended").arg(name)); }
        function onStubborn(key, name) { note.show(qsTr("%1 doesn't end").arg(name), "warning", qsTr("Force"), () => window.end({ key: key }, true)); }
    }
    Eye { id: eye; window: window }
    Frame { id: frame; window: window; radius: 12 }
    TextEdit { id: clip; visible: false; textFormat: TextEdit.PlainText }

    Shortcut { sequences: [StandardKey.Quit, StandardKey.Close]; onActivated: window.close() }
    Shortcut { sequence: "Ctrl+,"; enabled: !window.sheetOpen; onActivated: preferences.open = true }
    Shortcut { sequences: [StandardKey.Find]; enabled: !window.sheetOpen; onActivated: window.search() }
    Shortcut { sequence: "Ctrl+T"; enabled: !window.sheetOpen; onActivated: { window.go("processes"); processes.item.toggleTree(); } }
    Shortcut { sequence: "Delete"; enabled: !window.sheetOpen && window.page !== "overview" && !window.sight.item?.finder?.input.activeFocus; onActivated: window.endCurrent(false) }
    Shortcut { sequence: "Shift+Delete"; enabled: !window.sheetOpen && window.page !== "overview" && !window.sight.item?.finder?.input.activeFocus; onActivated: window.endCurrent(true) }
    Shortcut { sequence: "Alt+Left"; enabled: !window.sheetOpen; onActivated: if (window.page !== "overview" && window.sight.item.opened) window.sight.item.opened = ""; else window.go("overview") }
    Repeater {
        model: window.pages
        Item { required property int index; required property var modelData; Shortcut { sequence: "Ctrl+" + (index + 1); enabled: !window.sheetOpen; onActivated: window.go(modelData.id) } }
    }

    Rectangle {
        anchors.fill: parent
        radius: window.filled ? 0 : 12
        color: Theme.glass(frame.blur)
        border.width: window.filled ? 0 : 1
        border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(0, 0, 0, 0.1)
    }
    Rectangle {
        visible: !window.compact
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: window.filled ? 0 : 1 }
        width: window.sideWidth - 1
        topLeftRadius: window.filled ? 0 : 11
        bottomLeftRadius: topLeftRadius
        color: Theme.sideGlass()
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }
    }
    MouseArea { // any empty spot moves the window
        anchors.fill: parent
        property point from
        onPressed: mouse => { from = Qt.point(mouse.x, mouse.y); }
        onPositionChanged: mouse => {
            if (pressed && Math.hypot(mouse.x - from.x, mouse.y - from.y) > 5)
                window.startSystemMove();
        }
        onDoubleClicked: mouse => {
            if (mouse.y < 18 + Theme.px(30))
                window.filled ? window.showNormal() : window.showMaximized();
        }
    }
    Sidebar { visible: !window.compact; width: window.sideWidth; height: parent.height; app: window }

    Item {
        id: main
        anchors { fill: parent; leftMargin: window.compact ? 12 : window.sideWidth + 16; rightMargin: window.compact ? 12 : 16; topMargin: 12; bottomMargin: window.compact ? 12 : 16 }
        Text { x: window.compact ? 72 : 4; height: Theme.px(30); verticalAlignment: Text.AlignVCenter; width: corner.x - x - 8; elide: Text.ElideRight; text: window.pages.find(p => p.id === window.page).name; color: Theme.text; font.pixelSize: Theme.px(window.compact ? 15 : 19); font.weight: Font.DemiBold }
        Row {
            id: corner
            anchors.right: parent.right
            spacing: 2
            Repeater {
                model: window.compact ? window.pages : []
                GlyphButton { required property var modelData; width: Theme.px(30); height: width; glyph: modelData.glyph; label: modelData.name; active: window.page === modelData.id; onClicked: window.go(modelData.id) }
            }
            GlyphButton { width: Theme.px(30); height: width; glyph: "settings"; label: qsTr("Preferences"); onClicked: preferences.open = true }
        }
        Item {
            id: stage
            anchors { fill: parent; topMargin: 10 + Theme.px(30) }
            transform: Translate { id: slide }
            ParallelAnimation {
                id: turn
                NumberAnimation { target: stage; property: "opacity"; from: 0.2; to: 1; duration: Theme.calm; easing.type: Easing.OutCubic }
                NumberAnimation { target: slide; property: "y"; from: 10; to: 0; duration: Theme.calm; easing.type: Easing.OutCubic }
            }
            // each page is made when it is first seen, and only the one that shows is kept up to date
            component Page: Loader {
                required property string kind
                property bool met: false
                readonly property bool on: window.page === kind
                onOnChanged: if (on) met = true
                Component.onCompleted: if (on) met = true
                anchors.fill: parent
                active: on || met
                visible: on
                enabled: on
            }
            Page { id: overview; kind: "overview"; opacity: window.monitor.ready ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Theme.slow } } sourceComponent: Overview { app: window } }
            Page { id: apps; kind: "apps"; sourceComponent: ListPage { app: window; apps: true } }
            Page { id: processes; kind: "processes"; sourceComponent: ListPage { app: window; apps: false } }
        }
    }
    WindowButtons { x: 18; y: 2.5 + Theme.px(15); window: window }

    Toast { id: note; z: 30; lift: 18 }
    PreferencesSheet { id: preferences; app: window }
    AskSheet { id: ask }
    Picker { id: picker }

    Repeater { // the edges resize the window
        model: window.filled ? [] : [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge, Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]
        MouseArea {
            required property int modelData
            readonly property bool atLeft: modelData & Qt.LeftEdge
            readonly property bool atRight: modelData & Qt.RightEdge
            readonly property bool atTop: modelData & Qt.TopEdge
            readonly property bool atBottom: modelData & Qt.BottomEdge
            readonly property bool corner: (atLeft || atRight) && (atTop || atBottom)
            readonly property int thick: corner ? 10 : 5
            x: atRight ? window.width - thick : atLeft ? 0 : 10
            y: atBottom ? window.height - thick : atTop ? 0 : 10
            width: atLeft || atRight ? thick : window.width - 20
            height: atTop || atBottom ? thick : window.height - 20
            cursorShape: !corner ? (atLeft || atRight ? Qt.SizeHorCursor : Qt.SizeVerCursor) : atLeft === atTop ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            onPressed: window.startSystemResize(modelData)
        }
    }
}
