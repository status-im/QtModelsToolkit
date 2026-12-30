import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkitDemo

Button {
    id: root

    property string toolTip

    implicitHeight: Theme.controlHeight
    topPadding: 0
    bottomPadding: 0
    leftPadding: 10
    rightPadding: 10

    ToolTip.text: toolTip
    ToolTip.visible: toolTip && hovered
    ToolTip.delay: 500

    contentItem: Text {
        text: root.text
        font: root.font
        color: root.highlighted ? Theme.accentText : Theme.text
        opacity: root.enabled ? 1 : 0.4
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radius
        color: root.highlighted ? Theme.accent
             : root.hovered && root.enabled ? Theme.controlHovered : Theme.control
        border.color: Theme.border
        opacity: root.down ? 0.7 : 1

        FocusRing {
            visible: root.visualFocus
            radius: Theme.radius + 3
        }
    }
}
