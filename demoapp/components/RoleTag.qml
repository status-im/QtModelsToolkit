import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkit

// Name and value of a single role. Blinks when the value changes.
Rectangle {
    id: root

    property string role
    property var value

    // the value can be changed by clicking
    property bool editable: false

    signal clicked

    property bool completed: false

    function format(value: var): string {
        if (value === undefined || value === null)
            return "undefined"

        if (ModelQuery.isModel(value))
            return "model"

        if (typeof value === "string")
            return value === "" ? "\"\"" : value

        if (typeof value === "number")
            return Number.isInteger(value) ? value : value.toFixed(1)

        return typeof value === "object" ? JSON.stringify(value) : String(value)
    }

    implicitWidth: label.implicitWidth + 10
    implicitHeight: label.implicitHeight + 4

    radius: 4
    color: Qt.alpha(Theme.surface, 0.55)
    border.color: Theme.accent
    border.width: editable ? 1 : 0

    onValueChanged: if (completed) blink.restart()
    Component.onCompleted: completed = true

    Rectangle {
        id: blinkRect

        anchors.fill: parent

        radius: parent.radius
        color: Theme.orange
        opacity: 0
    }

    NumberAnimation {
        id: blink

        target: blinkRect
        property: "opacity"
        from: 0.8
        to: 0
        duration: 1200
    }

    Label {
        id: label

        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.width - 10)

        text: `${root.role}: ${root.format(root.value)}`
        textFormat: Text.PlainText
        font.pixelSize: Theme.smallFontSize
        font.italic: root.value === undefined
        opacity: root.value === undefined ? 0.6 : 1
        elide: Text.ElideRight
    }

    HoverHandler {
        id: hoverHandler

        enabled: root.editable
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        enabled: root.editable
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.clicked()
    }

    ToolTip.text: "Click to change the value"
    ToolTip.visible: hoverHandler.hovered
    ToolTip.delay: 500
}
