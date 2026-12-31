// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// An app or a process in the list. The line stays and what it says changes, see Rows.
Item {
    id: row
    required property var holder
    required property var item
    required property int index
    readonly property bool on: holder.opened === item.key
    height: Theme.px(34)
    Accessible.role: Accessible.ListItem
    Accessible.name: Say.group(item) + ", " + Say.percent(item.cpu) + ", " + Say.bytes(item.memory)
    Accessible.onPressAction: holder.open(item.key)

    component Cell: Text {
        property string column
        readonly property var place: row.holder.columns[column]
        visible: place !== undefined
        x: place?.x ?? 0
        width: place?.w ?? 0
        anchors.verticalCenter: parent.verticalCenter
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        textFormat: Text.PlainText
        color: Theme.dim
        font.pixelSize: Theme.px(12)
        font.features: ({ "tnum": 1 })
    }
    Rectangle {
        anchors.fill: parent
        radius: 11
        color: row.on ? Qt.alpha(Theme.accent, Theme.dark ? 0.22 : 0.14) : area.containsMouse ? Theme.hover : "transparent"
        border.width: row.ListView.isCurrentItem && row.ListView.view.activeFocus ? 2 : 0
        border.color: Theme.accent
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: mouse => {
            row.ListView.view.currentIndex = row.index;
            row.ListView.view.forceActiveFocus();
            if (mouse.button === Qt.RightButton)
                row.holder.menu(row.item, mapToItem(null, mouse.x, mouse.y));
            else
                row.holder.open(row.item.key);
        }
        onDoubleClicked: if (row.item.folds) row.holder.fold(row.item)
    }
    GlyphButton {
        id: fold
        visible: row.item.folds
        x: 6 + Math.min(row.item.depth, 12) * 16
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.px(22)
        height: width
        size: Theme.px(16)
        activeFocusOnTab: false
        glyph: row.item.open ? "keyboard-arrow-down" : "chevron-right"
        label: row.item.open ? qsTr("Close") : qsTr("Show what is inside")
        onClicked: row.holder.fold(row.item)
    }
    Picture { id: face; x: fold.x + 3 + Theme.px(22); anchors.verticalCenter: parent.verticalCenter; size: Theme.px(row.item.app ? 22 : 18); icon: row.item.icon; glyph: row.item.app ? "settings" : "terminal"; opacity: row.item.app || row.item.icon ? 1 : 0.7 }
    Text {
        id: name
        anchors { left: face.right; leftMargin: 9; verticalCenter: parent.verticalCenter }
        width: Math.min(implicitWidth, row.holder.nameWidth - x - 6)
        elide: Text.ElideRight
        text: Say.group(row.item)
        textFormat: Text.PlainText
        color: Theme.text
        font.pixelSize: Theme.px(13)
        font.weight: row.item.app ? Font.Medium : Font.Normal
    }
    Text { visible: row.item.count > 1 && x + width < row.holder.nameWidth; anchors { left: name.right; leftMargin: 7; baseline: name.baseline } text: row.item.count; color: Theme.faint; font.pixelSize: Theme.px(11); font.features: ({ "tnum": 1 }) }
    Rectangle { // the more it uses, the more it shows
        readonly property var place: row.holder.columns.cpu
        x: place.x + 8
        width: place.w
        height: Theme.px(22)
        radius: 7
        anchors.verticalCenter: parent.verticalCenter
        color: Qt.alpha(row.item.cpu >= 25 ? Theme.warning : Theme.processor, Math.min(0.42, row.item.cpu / 50))
    }
    Cell { column: "cpu"; text: Say.percent(row.item.cpu); color: row.item.cpu >= 0.05 ? Theme.text : Theme.faint }
    Cell { column: "memory"; text: row.item.memory ? Say.bytes(row.item.memory) : "" }
    Cell { column: "disk"; text: Say.quiet(row.item.disk) }
    Cell { column: "user"; text: row.item.user }
    Cell { column: "pid"; text: row.item.pid || "" }
}
