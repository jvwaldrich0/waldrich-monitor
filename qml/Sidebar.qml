// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The pages, and the computer in four lines while a list is open.
Item {
    id: side
    required property var app
    readonly property var now: app.monitor.now

    component Entry: Rectangle {
        id: entry
        required property string glyph
        required property string name
        required property string kind
        property string count
        readonly property bool on: side.app.page === kind
        width: parent.width
        height: Theme.px(32)
        radius: 10
        color: on ? Qt.alpha(Theme.accent, Theme.dark ? 0.24 : 0.16) : area.containsMouse ? Theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.quick } }
        border.width: activeFocus ? 2 : 0
        border.color: Theme.accent
        activeFocusOnTab: true
        Accessible.role: Accessible.ListItem
        Accessible.name: name
        Accessible.onPressAction: side.app.go(kind)
        Keys.onReturnPressed: side.app.go(kind)
        Keys.onSpacePressed: side.app.go(kind)
        Glyph { x: 10; anchors.verticalCenter: parent.verticalCenter; size: Theme.px(17); name: entry.glyph; color: entry.on ? Theme.accent : Theme.dim }
        Text { anchors { left: parent.left; leftMargin: 19 + Theme.px(17); right: number.left; rightMargin: 6; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: entry.name; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: entry.on ? Font.DemiBold : Font.Normal }
        Text { id: number; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } text: entry.count; color: Theme.dim; font.pixelSize: Theme.px(11); font.features: ({ "tnum": 1 }) }
        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: side.app.go(entry.kind) }
    }
    component Brief: Item {
        id: brief
        required property string name
        required property string value
        property real share: -1
        property color tint: Theme.accent
        width: parent.width
        height: (share < 0 ? 4 : 13) + Theme.px(14)
        Text { x: 10; text: brief.name; color: Theme.dim; font.pixelSize: Theme.px(11) }
        Text { anchors { right: parent.right; rightMargin: 10 } text: brief.value; color: Theme.text; font.pixelSize: Theme.px(11); font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
        Meter { visible: brief.share >= 0; x: 10; y: 5 + Theme.px(14); width: parent.width - 20; height: 4; share: brief.share; tint: brief.tint }
    }

    Column {
        anchors { fill: parent; topMargin: 32 + Theme.px(14); leftMargin: 8; rightMargin: 8 }
        spacing: 2
        Entry { glyph: "speed"; name: qsTr("Overview"); kind: "overview" }
        Entry { glyph: "apps"; name: qsTr("Apps"); kind: "apps" }
        Entry { glyph: "list"; name: qsTr("Processes"); kind: "processes"; count: side.app.monitor.counts.processes || "" }
    }
    Column {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 8; rightMargin: 8; bottomMargin: 14 }
        spacing: 9
        visible: opacity > 0
        opacity: side.app.page === "overview" ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Theme.calm } }
        Brief { name: qsTr("Processor"); value: Say.percent(side.now.cpu); share: (side.now.cpu ?? 0) / 100; tint: Theme.processor }
        Brief { name: qsTr("Memory"); value: Say.bytes(side.now.memoryUsed); share: side.now.memoryTotal ? side.now.memoryUsed / side.now.memoryTotal : 0; tint: Theme.memory }
        Brief { name: qsTr("Network"); value: Say.rate((side.now.down ?? 0) + (side.now.up ?? 0)) }
        Brief { name: qsTr("Disks"); value: Say.rate((side.now.reading ?? 0) + (side.now.writing ?? 0)) }
    }
}
