// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One app or process: what it did in the last two minutes, what it is, and how to end it.
Rectangle {
    id: panel
    required property var app
    property string key
    signal closed
    signal followed(string key)
    property var it: ({}) // stays while it fades out
    function read() {
        const next = app.monitor.info(key);
        if (next.name !== undefined)
            it = next;
    }
    onKeyChanged: if (key) { read(); flick.contentY = 0; }
    Connections { target: panel.app.monitor; enabled: panel.key !== ""; function onProcessed() { panel.read(); } }
    radius: 18
    color: Theme.row
    border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.06)

    component Words: Text { color: Theme.dim; font.pixelSize: Theme.px(11); textFormat: Text.PlainText; font.features: ({ "tnum": 1 }) }
    component Fact: Item {
        id: fact
        property string name
        property string value
        property bool link: false
        property bool named: false // the link is the name
        signal clicked
        visible: value !== ""
        width: parent.width
        height: Theme.px(20)
        Words { id: what; anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, parent.width - Theme.px(60)); elide: Text.ElideRight; text: fact.name; color: fact.named ? Theme.text : Theme.dim; font.pixelSize: Theme.px(12); font.underline: fact.named && touch.containsMouse }
        Text { anchors { left: what.right; leftMargin: 10; right: parent.right; verticalCenter: parent.verticalCenter } horizontalAlignment: Text.AlignRight; elide: Text.ElideMiddle; text: fact.value; textFormat: Text.PlainText; color: fact.named ? Theme.dim : fact.link ? Theme.accent : Theme.text; font.pixelSize: Theme.px(12); font.underline: !fact.named && touch.containsMouse; font.features: ({ "tnum": 1 }) }
        MouseArea { id: touch; enabled: fact.link; anchors.fill: parent; hoverEnabled: fact.link; cursorShape: Qt.PointingHandCursor; onClicked: fact.clicked() }
    }

    Item {
        id: head
        x: 14
        y: 12
        width: parent.width - 28
        height: Theme.px(40)
        Picture { id: face; anchors.verticalCenter: parent.verticalCenter; size: Theme.px(32); icon: panel.it.icon ?? ""; glyph: panel.it.app ? "settings" : "terminal" }
        Column {
            anchors { left: face.right; leftMargin: 11; right: shut.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
            spacing: 1
            Text { width: parent.width; elide: Text.ElideRight; text: panel.it.name === undefined ? "" : Say.group(panel.it); textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(15); font.weight: Font.DemiBold }
            Words { width: parent.width; elide: Text.ElideRight; text: panel.it.app ? qsTr("Processes: %1").arg(panel.it.count ?? 0) : [panel.it.of, Say.state(panel.it.state ?? "")].filter(t => t).join("  ·  ") }
        }
        GlyphButton { id: shut; anchors { right: parent.right; verticalCenter: parent.verticalCenter } glyph: "close"; label: qsTr("Close"); onClicked: panel.closed() }
    }
    Flickable {
        id: flick
        anchors { fill: parent; topMargin: 22 + Theme.px(40); bottomMargin: 26 + Math.max(Theme.px(32), whose.visible ? whose.height : 0); leftMargin: 14; rightMargin: 14 }
        acceptedButtons: Qt.NoButton
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: all.height
        Column {
            id: all
            width: parent.width
            spacing: 12
            Column {
                width: parent.width
                spacing: 6
                Fact { name: qsTr("Processor"); value: Say.percent(panel.it.cpu) }
                Trace { width: parent.width; height: Theme.px(52); least: 5; tint: Theme.processor; interval: panel.app.monitor.interval * 2; values: panel.it.cpuPast ?? [] }
            }
            Column {
                width: parent.width
                spacing: 6
                Fact { name: qsTr("Memory"); value: Say.bytes(panel.it.memory) }
                Trace { width: parent.width; height: Theme.px(52); least: 1048576; tint: Theme.memory; interval: panel.app.monitor.interval * 2; values: panel.it.memoryPast ?? []; say: v => Say.bytes(v) }
            }
            Column {
                width: parent.width
                spacing: 4
                Fact { name: qsTr("Disk now"); value: panel.it.mine ? Say.rate(panel.it.disk) : "" }
                Fact { name: qsTr("Read since it started"); value: panel.it.read >= 0 ? Say.bytes(panel.it.read) : "" }
                Fact { name: qsTr("Written since it started"); value: panel.it.written >= 0 ? Say.bytes(panel.it.written) : "" }
                Fact { name: qsTr("Shared memory"); value: panel.it.shared ? Say.bytes(panel.it.shared) : "" }
                Fact { name: qsTr("PID"); value: panel.it.pid ?? "" }
                Fact { name: qsTr("Started by"); value: panel.it.parent ?? ""; link: true; onClicked: panel.followed(panel.it.parentKey) }
                Fact { name: qsTr("User"); value: panel.it.user ?? "" }
                Fact { name: qsTr("Threads"); value: panel.it.threads ?? "" }
                Fact { name: qsTr("Priority"); value: panel.it.nice ? String(panel.it.nice) : "" }
                Fact { name: qsTr("Running for"); value: panel.it.age === undefined ? "" : Say.age(panel.it.age) }
            }
            Column { // the processes of an app that use the most
                visible: (panel.it.busiest ?? []).length > 1
                width: parent.width
                spacing: 4
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Repeater {
                    model: (panel.it.busiest ?? []).length > 1 ? panel.it.busiest : []
                    Fact { required property var modelData; name: modelData.name; value: Say.percent(modelData.cpu); link: true; named: true; onClicked: panel.followed(modelData.key) }
                }
            }
            Rectangle {
                visible: !!panel.it.command
                width: parent.width
                height: Math.min(Theme.px(120), line.implicitHeight + 20 + Theme.px(14))
                radius: 12
                color: Theme.action
                clip: true
                Words { x: 11; y: 8; text: qsTr("Command") }
                TextEdit { id: line; x: 11; y: 11 + Theme.px(14); width: parent.width - 22; text: panel.it.command ?? ""; readOnly: true; selectByMouse: true; wrapMode: TextEdit.WrapAnywhere; textFormat: TextEdit.PlainText; color: Theme.text; selectionColor: Qt.alpha(Theme.accent, 0.5); font.pixelSize: Theme.px(11); font.family: "monospace"; Accessible.name: qsTr("Command") }
            }
        }
    }
    Thumb { list: flick }
    Row {
        visible: panel.it.mine === true
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 }
        spacing: 8
        PillButton { danger: true; glyph: "stop-circle"; text: qsTr("End"); onClicked: panel.app.end(panel.it, false) }
        PillButton { text: qsTr("Force end"); onClicked: panel.app.end(panel.it, true) }
    }
    Words {
        id: whose
        visible: panel.it.mine === false
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 }
        wrapMode: Text.Wrap
        text: panel.it.app ? qsTr("Not an app. Its processes can be ended one by one.") : panel.it.kernel ? qsTr("Part of Linux itself.") : qsTr("Of another user, so it can't be ended from here.")
    }
}
