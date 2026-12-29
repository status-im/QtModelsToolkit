import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkitDemo

AbstractButton {
    id: root

    property string iconName
    property string toolTip
    property color color: Theme.text

    implicitWidth: 22
    implicitHeight: 22

    Accessible.name: toolTip

    ToolTip.text: toolTip
    ToolTip.visible: toolTip && hovered
    ToolTip.delay: 500

    contentItem: Item {
        Icon {
            anchors.centerIn: parent

            name: root.iconName
            color: root.color
            opacity: !root.enabled ? 0.25 : root.hovered ? 1 : 0.65
        }
    }

    background: Rectangle {
        radius: 4
        color: Theme.text
        opacity: root.down ? 0.2 : root.hovered ? 0.1 : 0
        border.color: Theme.accent
        border.width: root.visualFocus ? 1 : 0
    }
}
