import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

import QtModelsToolkitDemo

// Slider with a label and a current value.
RowLayout {
    id: root

    property alias text: label.text
    property alias from: slider.from
    property alias to: slider.to
    property alias value: slider.value

    spacing: Theme.spacing

    Label {
        id: label
    }

    Slider {
        id: slider

        Layout.fillWidth: true
        Layout.preferredWidth: 120

        implicitHeight: Theme.controlHeight
        padding: 0
        stepSize: 1

        background: Rectangle {
            y: (slider.height - height) / 2
            width: slider.width
            height: 4
            radius: 2
            color: Theme.border

            Rectangle {
                width: slider.visualPosition * parent.width
                height: parent.height
                radius: 2
                color: Theme.accent
            }
        }

        handle: Rectangle {
            x: slider.visualPosition * (slider.width - width)
            y: (slider.height - height) / 2

            implicitWidth: 16
            implicitHeight: 16
            radius: 8

            color: slider.pressed ? Theme.accent : Theme.surface
            border.color: Theme.accent
            border.width: 2

            FocusRing {
                visible: slider.visualFocus
                radius: 11
            }
        }
    }

    Label {
        Layout.preferredWidth: 28
        Layout.rightMargin: 8

        text: slider.value
        horizontalAlignment: Text.AlignRight
    }
}
