// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// All of the computer in one look.
Item {
    id: page
    required property var app
    readonly property var monitor: app.monitor
    readonly property var now: monitor.now
    readonly property var past: monitor.past
    readonly property int gap: 12
    readonly property var gpus: now.gpus ?? []
    readonly property var heat: now.heat ?? []
    readonly property var disks: now.disks ?? []
    function open(key) { app.show("apps", key); }

    // Rows of cards of the same height. What is left of the window is shared between them.
    readonly property var cards: [memory, network, graphics, heats, drives, busy].filter(c => c.wanted)
    readonly property int columns: width >= Theme.px(800) ? 3 : width >= Theme.px(560) ? 2 : 1
    readonly property var spots: {
        const w = (width - gap * (columns - 1)) / columns, rows = [];
        cards.forEach((c, i) => { const r = Math.floor(i / columns); rows[r] = Math.max(rows[r] ?? 0, c.base); });
        const need = hero.base + rows.reduce((a, b) => a + b + gap, 0);
        const spare = Math.min(110, Math.max(0, flick.height - need) / (rows.length + 1));
        const out = { hero: hero.base + spare, all: need + spare * (rows.length + 1) };
        let y = out.hero + gap;
        cards.forEach((c, i) => {
            const r = Math.floor(i / columns), alone = i === cards.length - 1 ? columns - i % columns : 1; // the last one fills its row
            out[c.kind] = { x: (i % columns) * (w + gap), y: y, w: w * alone + gap * (alone - 1), h: rows[r] + spare };
            if (i % columns === columns - 1)
                y += rows[r] + spare + gap;
        });
        return out;
    }
    component Spot: Panel {
        required property string kind
        required property real base // its height without what is shared; said, not measured, or it would chase itself
        property bool wanted: true
        readonly property var spot: page.spots[kind]
        readonly property real spare: Math.max(0, height - base)
        visible: wanted
        x: spot?.x ?? 0
        y: spot?.y ?? 0
        width: spot?.w ?? 300
        height: spot?.h ?? base
    }
    component Small: Text { color: Theme.dim; font.pixelSize: Theme.px(11); textFormat: Text.PlainText; font.features: ({ "tnum": 1 }) }

    Flickable {
        id: flick
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: page.spots.all

        Panel {
            id: hero
            readonly property real base: 55 + Theme.px(22) + Theme.px(84) + Theme.px(30) + foot.height
            width: parent.width
            height: page.spots.hero
            glyph: "memory"
            name: qsTr("Processor")
            note: page.now.cpuName ?? ""
            tint: Theme.processor
            value: Say.percent(page.now.cpu)
            Trace { width: parent.width; height: Theme.px(84) + Math.max(0, hero.height - hero.base); most: 100; tint: Theme.processor; interval: page.monitor.interval; values: page.past.cpu }
            Row { // the cores
                id: cores
                readonly property int count: page.now.cores?.length ?? 0
                width: parent.width
                height: Theme.px(30)
                spacing: count > 24 ? 2 : 4
                Repeater {
                    model: cores.count
                    Rectangle {
                        required property int index
                        readonly property real use: page.now.cores[index] ?? 0
                        width: (cores.width - cores.spacing * (cores.count - 1)) / cores.count
                        height: cores.height
                        radius: Math.min(5, width / 3)
                        color: Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.06)
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: Math.max(2, parent.height * parent.use / 100)
                            radius: parent.radius
                            color: Qt.alpha(Say.level(parent.use) ?? Theme.processor, 0.45 + 0.55 * parent.use / 100)
                        }
                        HoverHandler { id: core }
                        Tip { shown: core.hovered; above: true; text: qsTr("Core %1: %2").arg(parent.index + 1).arg(Say.percent(parent.use)) }
                    }
                }
            }
            Flow {
                id: foot
                width: parent.width
                spacing: 16
                Small { visible: page.now.clock > 0; text: qsTr("Up to %1 GHz now").arg(Say.number(page.now.clock, 1)) }
                Small { text: qsTr("Load %1").arg(Say.number(page.now.load, 2)) }
                Small { text: qsTr("Processes: %1").arg(page.monitor.counts.processes) }
                Small { text: qsTr("Threads: %1").arg(page.monitor.counts.threads) }
                Small { text: qsTr("On for %1").arg(Say.age(page.now.uptime)) }
            }
        }

        Spot {
            id: memory
            kind: "memory"
            base: 46 + Theme.px(22) + Theme.px(54) + Theme.px(14)
            readonly property real share: page.now.memoryTotal ? page.now.memoryUsed / page.now.memoryTotal : 0
            glyph: "memory-alt"
            name: qsTr("Memory")
            note: qsTr("of %1").arg(Say.bytes(page.now.memoryTotal))
            tint: Theme.memory
            value: Say.bytes(page.now.memoryUsed)
            Trace { width: parent.width; height: implicitHeight + memory.spare; most: page.now.memoryTotal ?? 1; tint: Theme.memory; interval: page.monitor.interval; values: page.past.memoryUsed; say: v => Say.bytes(v) }
            Item {
                width: parent.width
                height: Theme.px(14)
                Small { text: Say.percent(memory.share * 100) + "  ·  " + qsTr("Cache %1").arg(Say.bytes(page.now.memoryCache)); width: parent.width - swap.width - 10; elide: Text.ElideRight }
                Small { id: swap; visible: page.now.swapTotal > 0; anchors.right: parent.right; text: visible ? qsTr("Swap %1").arg(Say.percent(100 * page.now.swapUsed / page.now.swapTotal)) : ""; color: page.now.swapUsed > page.now.swapTotal * 0.85 ? Theme.warning : Theme.dim }
            }
        }
        Spot {
            id: network
            kind: "network"
            base: 46 + Theme.px(22) + Theme.px(54) + Theme.px(14)
            glyph: "lan"
            name: qsTr("Network")
            tint: Theme.network
            value: Say.rate(page.now.down)
            Trace { width: parent.width; height: implicitHeight + network.spare; least: 65536; tint: Theme.network; interval: page.monitor.interval; values: page.past.down; others: page.past.up; say: v => Say.rate(v) }
            Item {
                width: parent.width
                height: Theme.px(14)
                Row {
                    spacing: 4
                    Glyph { name: "arrow-downward"; size: Theme.px(12); color: Theme.network; anchors.verticalCenter: parent.verticalCenter }
                    Small { text: Say.bytes(page.now.received) }
                    Item { width: 8; height: 1 }
                    Glyph { name: "arrow-upward"; size: Theme.px(12); color: Theme.dim; anchors.verticalCenter: parent.verticalCenter }
                    Small { text: Say.bytes(page.now.sent) }
                }
                Small { anchors.right: parent.right; text: "↑ " + Say.rate(page.now.up) }
            }
        }
        Spot {
            id: graphics
            kind: "graphics"
            base: page.gpus.length === 1 ? 44 + Theme.px(22) + Theme.px(54) + Theme.px(14) : 28 + Theme.px(22) + (16 + Theme.px(22) + Theme.px(14)) * page.gpus.length
            wanted: page.gpus.length > 0
            glyph: "developer-board"
            name: qsTr("Graphics")
            tint: Theme.graphics
            value: page.gpus.length === 1 && !page.gpus[0].asleep ? Say.percent(page.gpus[0].use) : ""
            Repeater {
                model: page.gpus.length
                Column {
                    id: gpu
                    required property int index
                    readonly property var card: page.gpus[index] ?? ({})
                    readonly property bool alone: page.gpus.length === 1
                    width: parent.width
                    spacing: 7
                    Trace { width: parent.width; height: gpu.alone ? implicitHeight + graphics.spare : Theme.px(22) + graphics.spare / page.gpus.length; most: 100; tint: Theme.graphics; interval: page.monitor.interval; values: page.past["gpu" + gpu.index] }
                    Item {
                        width: parent.width
                        height: Theme.px(14)
                        Small { width: parent.width - more.width - 10; elide: Text.ElideRight; text: gpu.card.name ?? "" }
                        Small {
                            id: more
                            anchors.right: parent.right
                            text: gpu.card.asleep ? qsTr("Asleep, to save power") : [gpu.alone ? "" : (gpu.card.estimated ? "≈ " : "") + Say.percent(gpu.card.use), !gpu.card.memoryTotal ? "" : gpu.alone ? qsTr("%1 of %2").arg(Say.bytes(gpu.card.memoryUsed)).arg(Say.bytes(gpu.card.memoryTotal)) : Say.bytes(gpu.card.memoryUsed), gpu.card.heat ? Say.degrees(gpu.card.heat) : ""].filter(t => t).join("  ·  ")
                        }
                    }
                }
            }
        }
        Spot {
            id: heats
            kind: "heats"
            base: 29 + Theme.px(22) + (10 + Theme.px(14)) * Math.min(4, page.heat.length)
            wanted: page.heat.length > 0
            glyph: "device-thermostat"
            name: qsTr("Temperatures")
            tint: page.heat.length ? Say.heat(page.heat[0].value, page.heat[0].limit) : Theme.good
            value: page.heat.length ? Say.degrees(page.heat[0].value) : ""
            Column {
                width: parent.width
                topPadding: 2 + heats.spare / 3
                spacing: 10 + heats.spare / 5
                Repeater {
                    model: Math.min(4, page.heat.length)
                    Item {
                        id: warm
                        required property int index
                        readonly property var it: page.heat[index] ?? ({ value: 0, limit: 100 })
                        width: parent.width
                        height: Theme.px(14)
                        Small { id: part; width: Theme.px(92); elide: Text.ElideRight; text: ({ cpu: qsTr("Processor"), disk: qsTr("Disk"), memory: qsTr("Memory"), wifi: "Wi-Fi" })[warm.it.kind] + (warm.it.name ? " " + warm.it.name : "") }
                        Meter { anchors { left: part.right; right: hot.left; rightMargin: 10; verticalCenter: parent.verticalCenter } share: warm.it.value / warm.it.limit; tint: Say.heat(warm.it.value, warm.it.limit) }
                        Small { id: hot; width: Theme.px(40); anchors.right: parent.right; horizontalAlignment: Text.AlignRight; color: Theme.text; text: Say.degrees(warm.it.value) }
                    }
                }
            }
        }
        Spot {
            id: drives
            kind: "drives"
            base: 46 + Theme.px(22) + Theme.px(34) + Theme.px(14) + (19 + Theme.px(14)) * page.disks.length
            glyph: "hard-drive"
            name: qsTr("Disks")
            tint: Theme.disk
            value: Say.rate((page.now.reading ?? 0) + (page.now.writing ?? 0))
            Trace { width: parent.width; height: Theme.px(34) + drives.spare; least: 1048576; tint: Theme.disk; interval: page.monitor.interval; values: page.past.reading; others: page.past.writing; say: v => Say.rate(v) }
            Small { width: parent.width; elide: Text.ElideRight; text: qsTr("Read %1").arg(Say.rate(page.now.reading)) + "  ·  " + qsTr("Write %1").arg(Say.rate(page.now.writing)) }
            Repeater {
                model: page.disks.length
                Column {
                    id: disk
                    required property int index
                    readonly property var it: page.disks[index] ?? ({ path: "/", total: 1, available: 1 })
                    readonly property real share: 1 - it.available / it.total
                    width: parent.width
                    spacing: 5
                    Item {
                        width: parent.width
                        height: Theme.px(14)
                        Small { width: parent.width - left.width - 10; elide: Text.ElideRight; color: Theme.text; text: disk.it.path === "/" ? qsTr("System") : disk.it.path === "/home" ? qsTr("Home") : disk.it.path.split("/").pop() }
                        Small { id: left; anchors.right: parent.right; text: qsTr("%1 free of %2").arg(Say.bytes(disk.it.available)).arg(Say.bytes(disk.it.total)) }
                    }
                    Meter { width: parent.width; share: disk.share; tint: Say.level(disk.share * 100) ?? Theme.disk }
                }
            }
        }
        Spot {
            id: busy
            kind: "busy"
            base: 37 + Theme.px(22) + 5 * Theme.px(27)
            glyph: "monitor-heart"
            name: qsTr("Using the most")
            tint: Theme.dim
            tools: GlyphButton { glyph: "chevron-right"; label: qsTr("All apps"); y: 5; onClicked: page.app.go("apps") }
            Column {
                width: parent.width
                spacing: busy.spare / 6
                Repeater {
                    model: page.monitor.top.length
                    Rectangle {
                        id: line
                        required property int index
                        readonly property var it: page.monitor.top[index] ?? ({ name: "", icon: "", key: "" })
                        x: -6
                        width: parent.width + 12
                        height: Theme.px(27)
                        radius: 9
                        color: area.containsMouse ? Theme.hover : "transparent"
                        border.width: activeFocus ? 2 : 0
                        border.color: Theme.accent
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: it.name
                        Accessible.onPressAction: page.open(it.key)
                        Keys.onReturnPressed: page.open(it.key)
                        Keys.onSpacePressed: page.open(it.key)
                        Picture { id: face; x: 6; anchors.verticalCenter: parent.verticalCenter; size: Theme.px(18); icon: line.it.icon }
                        Text { anchors { left: face.right; leftMargin: 9; right: use.left; rightMargin: 6; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: line.it.name; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(12) }
                        Small { id: use; width: Theme.px(46); anchors { right: room.left; verticalCenter: parent.verticalCenter } horizontalAlignment: Text.AlignRight; text: Say.percent(line.it.cpu); color: line.it.cpu >= 25 ? Theme.warning : Theme.dim }
                        Small { id: room; width: Theme.px(68); anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } horizontalAlignment: Text.AlignRight; text: Say.bytes(line.it.memory) }
                        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: page.open(line.it.key) }
                    }
                }
            }
        }
    }
    Thumb { list: flick }
}
