// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One thing that is measured: its name, how much, and the rest below.
Card {
    id: panel
    property string glyph
    property string name
    property string value
    property string note
    property color tint: Theme.accent
    pad: 14
    spacing: 9
    Item {
        width: parent.width
        height: Theme.px(22)
        Glyph { id: mark; anchors.verticalCenter: parent.verticalCenter; name: panel.glyph; size: Theme.px(17); color: panel.tint }
        Text { id: title; anchors { left: mark.right; leftMargin: 8; verticalCenter: parent.verticalCenter } text: panel.name; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: Font.DemiBold }
        Text { anchors { left: title.right; leftMargin: 8; right: amount.left; rightMargin: 8; baseline: title.baseline } elide: Text.ElideRight; text: panel.note; textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(11) }
        Text { id: amount; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: panel.value; color: Theme.text; font.pixelSize: Theme.px(17); font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
    }
}
