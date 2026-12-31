// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The apps, or the processes.
Item {
    id: page
    required property var app
    required property bool apps
    property string opened // the key of what is open beside the list
    property alias finder: finder
    property alias list: list
    readonly property bool split: width >= Theme.px(660)
    property real reveal: opened ? 1 : 0
    Behavior on reveal { NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
    readonly property int whole: split ? Math.min(Theme.px(340), width * 0.44) : width
    readonly property int listWidth: width - (split ? Math.round((whole + 12) * reveal) : 0)

    // which columns fit, from the most to the least useful
    readonly property var columns: {
        const all = [["cpu", 62], ["memory", 82], ["disk", 86], ["pid", 62], ["user", 96]].filter(c => c[0] === "pid" ? !apps : c[0] !== "user" || !apps && rows.scope !== "mine");
        let room = listWidth - 14 - Theme.px(apps ? 180 : 200);
        const kept = all.filter(([name, w]) => (room -= Theme.px(w)) >= 0 || name === "cpu");
        const out = {};
        let x = listWidth - 14;
        for (const name of ["disk", "memory", "cpu", "pid", "user"]) {
            const c = kept.find(k => k[0] === name);
            if (c)
                out[name] = { x: x -= Theme.px(c[1]), w: Theme.px(c[1]) };
        }
        out.end = x;
        return out;
    }
    readonly property int nameWidth: columns.end

    function open(key) { opened = opened === key ? "" : key; }
    function look(key) { // from another page
        finder.text = "";
        rows.reveal(key);
        opened = key;
        Qt.callLater(place);
    }
    function place() {
        const i = rows.find(opened);
        if (i >= 0) {
            list.currentIndex = i;
            list.positionViewAtIndex(i, ListView.Contain);
        }
    }
    function fold(item) { rows.fold(item.key, !item.open); }
    function menu(item, at) { app.menu(item, at); }
    function sortBy(column) {
        if (rows.sort === column)
            return void (rows.down = !rows.down);
        rows.down = !["name", "user"].includes(column);
        rows.sort = column;
        list.positionViewAtBeginning();
    }
    function current() { return opened || chosen; }
    property string chosen // the line that the keyboard is on: it goes with its process when the order changes
    property bool moving: false
    Component.onCompleted: list.forceActiveFocus()

    // it ended, or it isn't seen anymore
    Connections {
        target: page.app.monitor
        function onProcessed() { if (page.opened && page.app.monitor.info(page.opened).name === undefined) page.opened = ""; }
    }

    TextBox {
        id: finder
        visible: page.split || page.reveal < 1
        opacity: page.split ? 1 : 1 - page.reveal
        width: Math.min(Theme.px(380), page.listWidth - (page.apps ? 0 : filters.width + 10))
        height: Theme.px(36)
        atRight: false
        hint: qsTr("Search")
        input.leftPadding: 8 + Theme.px(16)
        room: text ? Theme.px(24) : 0
        onTextChanged: list.positionViewAtBeginning()
        onAccepted: if (list.count) { list.currentIndex = 0; list.forceActiveFocus(); }
        Keys.onDownPressed: { list.currentIndex = 0; list.forceActiveFocus(); }
        Keys.onEscapePressed: { text = ""; list.forceActiveFocus(); }
        Glyph { x: 12; anchors.verticalCenter: parent.verticalCenter; name: "search"; size: Theme.px(16); color: Theme.dim }
        GlyphButton { visible: finder.text !== ""; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } width: Theme.px(24); height: width; size: Theme.px(15); glyph: "close"; label: qsTr("Clear"); onClicked: { finder.text = ""; finder.input.forceActiveFocus(); } }
    }
    Row {
        id: filters
        visible: !page.apps && finder.visible
        opacity: finder.opacity
        x: page.listWidth - width
        height: Theme.px(36)
        spacing: 4
        readonly property var scopes: [{ id: "mine", name: qsTr("Mine") }, { id: "system", name: qsTr("System") }, { id: "all", name: qsTr("All") }]
        Chip {
            anchors.verticalCenter: parent.verticalCenter
            set: rows.scope !== "all"
            tint: Theme.accent
            glyph: "person"
            text: filters.scopes.find(s => s.id === rows.scope).name
            onClicked: page.app.pick(filters.scopes, filters.scopes.findIndex(s => s.id === rows.scope), mapToItem(null, 0, height + 4), i => rows.scope = filters.scopes[i].id)
        }
        GlyphButton { anchors.verticalCenter: parent.verticalCenter; width: Theme.px(30); height: width; glyph: "account-tree"; active: rows.tree; label: rows.tree ? qsTr("As a list") : qsTr("As a tree"); onClicked: page.toggleTree() }
    }
    function toggleTree() { rows.tree = !rows.tree; }

    Item {
        id: head
        y: 8 + finder.height
        visible: finder.visible
        opacity: finder.opacity
        width: page.listWidth
        height: Theme.px(26)
        component Title: Item {
            id: title
            required property string column
            required property string text
            property bool atRight: true
            readonly property var place: page.columns[column] ?? { x: 8, w: Theme.px(90) }
            readonly property bool on: rows.sort === column
            visible: column === "name" || page.columns[column] !== undefined
            x: place.x
            width: place.w
            height: parent.height
            activeFocusOnTab: visible
            Accessible.role: Accessible.ColumnHeader
            Accessible.name: qsTr("Sort by %1").arg(text)
            Accessible.onPressAction: page.sortBy(column)
            Keys.onSpacePressed: page.sortBy(column)
            Keys.onReturnPressed: page.sortBy(column)
            Rectangle { visible: title.activeFocus; anchors { fill: parent; rightMargin: -6 } radius: 7; color: "transparent"; border.color: Theme.accent; border.width: 2 }
            Text { id: words; anchors { verticalCenter: parent.verticalCenter; right: title.atRight ? parent.right : undefined; left: title.atRight ? undefined : parent.left; leftMargin: 4 + Theme.px(22) } text: title.text; color: title.on || touch.containsMouse ? Theme.text : Theme.dim; font.pixelSize: Theme.px(11); font.weight: Font.DemiBold }
            Glyph { visible: title.on; anchors { verticalCenter: parent.verticalCenter; right: title.atRight ? words.left : undefined; left: title.atRight ? undefined : words.right; margins: 2 } name: rows.down ? "arrow-downward" : "arrow-upward"; size: Theme.px(11); color: Theme.accent }
            MouseArea { id: touch; anchors.fill: parent; hoverEnabled: true; onClicked: page.sortBy(title.column) }
        }
        Title { column: "name"; text: qsTr("Name"); atRight: false }
        Title { column: "cpu"; text: qsTr("CPU") }
        Title { column: "memory"; text: qsTr("Memory") }
        Title { column: "disk"; text: qsTr("Disk") }
        Title { column: "user"; text: qsTr("User") }
        Title { column: "pid"; text: qsTr("PID") }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
    }
    ListView {
        id: list
        anchors { fill: parent; topMargin: head.y + head.height + 4; rightMargin: page.width - page.listWidth }
        visible: finder.visible
        enabled: page.split || !page.opened
        opacity: finder.opacity
        acceptedButtons: Qt.NoButton
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        highlightMoveDuration: 0
        activeFocusOnTab: true
        bottomMargin: 10
        currentIndex: -1
        onCurrentIndexChanged: if (!page.moving) page.chosen = rows.at(currentIndex).key ?? ""
        model: Rows { id: rows; monitor: page.app.monitor; apps: page.apps; words: finder.text
            onCounted: {
                page.moving = true;
                list.currentIndex = page.chosen ? find(page.chosen) : -1;
                if (list.currentIndex < 0)
                    page.chosen = "";
                page.moving = false;
            }
        }
        delegate: Line { width: list.width; holder: page }
        Keys.onReturnPressed: page.open(rows.at(currentIndex).key)
        Keys.onEscapePressed: page.opened ? page.opened = "" : finder.text = ""
        Keys.onRightPressed: { const it = rows.at(currentIndex); if (it.folds && !it.open) page.fold(it); }
        Keys.onLeftPressed: { const it = rows.at(currentIndex); if (it.folds && it.open) page.fold(it); }
        Keys.onPressed: event => { // typing searches
            if (event.text.length === 1 && event.text > " " && event.key !== Qt.Key_Delete && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
                finder.text = event.text;
                finder.input.forceActiveFocus();
                finder.input.cursorPosition = 1;
                event.accepted = true;
            }
        }
    }
    Thumb { list: list }
    Column {
        visible: list.count === 0 && page.app.monitor.ready && finder.visible
        x: (page.listWidth - width) / 2
        y: Math.max(Theme.px(120), parent.height * 0.36)
        spacing: 10
        Glyph { anchors.horizontalCenter: parent.horizontalCenter; size: Theme.px(40); name: "search"; color: Theme.faint }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Nothing found"); color: Theme.dim; font.pixelSize: Theme.px(13) }
    }
    Details {
        visible: page.reveal > 0
        enabled: page.opened !== ""
        opacity: page.reveal
        width: page.whole
        height: parent.height
        x: page.width - width + 40 * (1 - page.reveal)
        app: page.app
        key: page.opened
        onClosed: { page.opened = ""; list.forceActiveFocus(); }
        onFollowed: key => page.look(key)
    }
}
