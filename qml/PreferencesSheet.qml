// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Sheet {
    id: sheet
    required property var app
    glyph: "settings"
    light: true
    title: qsTr("Preferences")
    subtitle: "Monitor " + Qt.application.version
    Item {
        width: parent.width
        height: Math.max(Theme.px(28), words.height)
        Column {
            id: words
            width: parent.width - chip.width - 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text { width: parent.width; wrapMode: Text.Wrap; text: qsTr("Read the computer"); color: Theme.text; font.pixelSize: Theme.px(13) }
            Text { width: parent.width; wrapMode: Text.Wrap; text: qsTr("The list of processes takes twice as long. Nothing is read while the window can't be seen."); color: Theme.dim; font.pixelSize: Theme.px(11) }
        }
        Chip {
            id: chip
            readonly property var steps: [1, 2, 5]
            function name(s) { return qsTr("Every %1 s").arg(s); }
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            set: true
            tint: Theme.accent
            text: name(sheet.app.monitor.interval)
            onClicked: sheet.app.pick(steps.map(s => ({ name: name(s) })), steps.indexOf(sheet.app.monitor.interval), mapToItem(null, 0, height + 4), i => sheet.app.monitor.interval = steps[i])
        }
    }
    buttons: PillButton { primary: true; text: qsTr("Done"); onClicked: sheet.open = false }
}
