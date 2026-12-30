pragma Singleton

import QtQuick

// Colors and sizes shared by the whole app. Follows the system color scheme
// until "dark" is set explicitly.
QtObject {
    property bool dark: Application.styleHints.colorScheme === Qt.ColorScheme.Dark

    readonly property color window: dark ? "#15181d" : "#f3f4f7"
    readonly property color sidebar: dark ? "#1a1e24" : "#e9ebf0"
    readonly property color surface: dark ? "#1f242b" : "#ffffff"
    readonly property color control: dark ? "#2b313a" : "#f3f4f7"
    readonly property color controlHovered: dark ? "#363d48" : "#e6e9ef"
    readonly property color border: dark ? "#363d48" : "#d5d9e0"
    readonly property color text: dark ? "#e7eaef" : "#1d2430"
    readonly property color mutedText: dark ? "#9aa4b2" : "#5d6777"
    readonly property color accent: dark ? "#86a2ff" : "#3d5bd9"
    readonly property color accentText: dark ? "#10141c" : "#ffffff"

    readonly property color green: dark ? "#6cc88b" : "#1f8347"
    readonly property color red: dark ? "#f0868a" : "#c4353b"
    readonly property color orange: dark ? "#e8a860" : "#ab5f00"
    readonly property color blue: dark ? "#74b4f0" : "#1b6db5"
    readonly property color purple: dark ? "#c39bf0" : "#7f45bf"

    // colors distinguishing source models or groups
    readonly property list<color> markers: [blue, orange, green, purple, red]

    readonly property int spacing: 8
    readonly property int radius: 6
    readonly property int controlHeight: 28
    readonly property int fontSize: 13
    readonly property int smallFontSize: 11
    readonly property string monospaceFont: Qt.platform.os === "osx" ? "Menlo"
                                          : Qt.platform.os === "windows" ? "Consolas"
                                          : "monospace"

    // Background of a row. The same key gives always the same color, which makes
    // it possible to follow an item through all models of an example.
    function rowColor(key: var): color {
        if (key === undefined || key === "")
            return control

        let number = Number(key)

        if (isNaN(number)) {
            // marks added by editing don't change the color
            const text = String(key).replace(/[*!]+$/, "")

            number = 0

            for (const character of text)
                number = (number * 31 + character.charCodeAt(0)) % 9973
        }

        const hue = Math.abs(number * 0.381966) % 1

        return dark ? Qt.hsla(hue, 0.32, 0.26, 1) : Qt.hsla(hue, 0.65, 0.88, 1)
    }

    // the item of the list following the given one, the first one when not found
    function nextOf(list: var, item: var): var {
        return list[(list.indexOf(item) + 1) % list.length]
    }
}
