import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkitDemo

TextField {
    id: root

    implicitWidth: 120
    implicitHeight: Theme.controlHeight
    leftPadding: 8
    rightPadding: 8
    topPadding: 4
    bottomPadding: 4

    color: Theme.text
    placeholderTextColor: Theme.mutedText
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    selectByMouse: true

    background: Rectangle {
        radius: Theme.radius
        color: Theme.control
        border.color: root.activeFocus ? Theme.accent : Theme.border
    }
}
