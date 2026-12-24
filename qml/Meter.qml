// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// How full something is.
Rectangle {
    id: meter
    property real share: 0 // 0 to 1
    property color tint: Theme.accent
    implicitWidth: 100
    implicitHeight: 5
    radius: height / 2
    color: Theme.dark ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0, 0, 0, 0.09)
    Rectangle {
        width: Math.max(meter.share > 0 ? parent.height : 0, parent.width * Math.min(1, meter.share))
        height: parent.height
        radius: parent.radius
        color: meter.tint
        Behavior on color { ColorAnimation { duration: Theme.calm } }
    }
}
