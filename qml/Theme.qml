// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// Follows the color scheme of the system. The glass is the window color, tinted enough
// for a bright wallpaper not to wash it out.
QtObject {
    readonly property SystemPalette palette: SystemPalette {}
    readonly property bool dark: palette.window.hslLightness < 0.5
    readonly property color text: palette.windowText
    readonly property color dim: Qt.alpha(text, 0.58)
    readonly property color faint: Qt.alpha(text, 0.34)
    readonly property color accent: palette.highlight
    readonly property color accentText: palette.highlightedText
    readonly property color warning: dark ? "#ff9f0a" : "#c25e00"
    readonly property color danger: dark ? "#ff5d55" : "#d92d20"
    readonly property color good: dark ? "#32d15a" : "#1c9a3f"
    readonly property color sheet: dark ? Qt.lighter(palette.window, 1.12) : palette.window
    readonly property color field: dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(1, 1, 1, 0.75)
    readonly property color line: dark ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0, 0, 0, 0.1)
    readonly property color popup: dark ? Qt.lighter(palette.window, 1.35) : "#ffffff"
    readonly property color action: dark ? Qt.rgba(1, 1, 1, 0.055) : Qt.rgba(0, 0, 0, 0.055)
    readonly property color row: dark ? Qt.rgba(1, 1, 1, 0.03) : Qt.rgba(1, 1, 1, 0.42)
    readonly property color hover: dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06)

    // one for each thing that is measured
    readonly property color processor: accent
    readonly property color memory: dark ? "#a97bff" : "#7a45e0"
    readonly property color network: dark ? "#2fd0b0" : "#0b8f78"
    readonly property color disk: dark ? "#ffb340" : "#b96a00"
    readonly property color graphics: dark ? "#ff6fae" : "#cc2f78"

    readonly property real pace: Desktop.pace // of the animations, 0 is none
    readonly property int quick: 120 * pace
    readonly property int calm: 200 * pace
    readonly property int slow: 260 * pace

    // A size in pixels, for the text size of the system. Also for what is around text and has to grow with it.
    function px(size) {
        return Math.round(size * Desktop.textScale);
    }
    function glass(blur) {
        if (!blur)
            return palette.window;
        return dark ? Qt.alpha(Qt.darker(palette.window, 1.6), 0.88) : Qt.alpha(palette.window, 0.8);
    }
    function sideGlass() {
        return dark ? Qt.rgba(0, 0, 0, 0.2) : Qt.rgba(1, 1, 1, 0.3);
    }
}
