// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// Numbers in words, as they are written where the user lives.
QtObject {
    function number(value, digits) { return Number(value || 0).toLocaleString(Qt.locale(), "f", digits ?? 0); }
    function percent(value) { return number(value, value > 0.05 && value < 9.95 ? 1 : 0) + "%"; }
    function bytes(value) {
        const units = [qsTr("B"), "KiB", "MiB", "GiB", "TiB", "PiB"];
        let i = 0, v = Math.max(0, value || 0);
        for (; v >= 1000 && i < 5; ++i)
            v /= 1024;
        return number(v, i > 0 && v < 99.95 ? 1 : 0) + " " + units[i];
    }
    function rate(value) { return qsTr("%1/s").arg(bytes(value < 1 ? 0 : value)); }
    function quiet(value) { return value < 1 ? "" : rate(value); } // a list full of zeros is hard to read
    function degrees(value) { return number(value) + " °C"; }
    function age(seconds) { // the two biggest parts
        const d = Math.floor(seconds / 86400), h = Math.floor(seconds / 3600) % 24, m = Math.floor(seconds / 60) % 60;
        if (d)
            return qsTr("%1 d %2 h").arg(d).arg(h);
        if (h)
            return qsTr("%1 h %2 min").arg(h).arg(m);
        return m ? qsTr("%1 min").arg(m) : qsTr("%1 s").arg(Math.floor(seconds));
    }
    function heat(value, limit) { return value >= limit * 0.95 ? Theme.danger : value >= limit * 0.82 ? Theme.warning : Theme.good; }
    function level(value) { return value >= 95 ? Theme.danger : value >= 85 ? Theme.warning : null; }
    function state(letter) {
        return ({ R: qsTr("Running"), S: qsTr("Waiting"), I: qsTr("Waiting"), D: qsTr("Waiting for the disk"), T: qsTr("Stopped"), t: qsTr("Stopped"), Z: qsTr("Ended, not collected") })[letter] ?? letter;
    }
    function group(item) { // what isn't an app has no name of its own
        return item.key === "session" ? qsTr("Desktop and services") : item.key === "system" ? qsTr("System") : item.name;
    }
}
