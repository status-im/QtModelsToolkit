import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkitDemo

CheckBox {
    id: root

    property string toolTip

    implicitHeight: Theme.controlHeight
    padding: 0
    spacing: 6

    // separates the label from the next control, which may be a check box too
    rightPadding: 8

    ToolTip.text: toolTip
    ToolTip.visible: toolTip && hovered
    ToolTip.delay: 500

    indicator: Rectangle {
        x: root.leftPadding
        y: (root.height - height) / 2

        implicitWidth: 18
        implicitHeight: 18
        radius: 4

        color: root.checked ? Theme.accent : Theme.control
        border.color: root.checked ? Theme.accent : Theme.border
        opacity: root.enabled ? 1 : 0.4

        Icon {
            anchors.centerIn: parent

            name: "check"
            color: Theme.accentText
            visible: root.checked
        }

        FocusRing {
            visible: root.visualFocus
            radius: 7
        }
    }

    contentItem: Text {
        leftPadding: root.indicator.width + (text ? root.spacing : 0)

        text: root.text
        font: root.font
        color: Theme.text
        opacity: root.enabled ? 1 : 0.4
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
