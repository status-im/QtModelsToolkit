import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkitDemo

ComboBox {
    id: root

    implicitHeight: Theme.controlHeight

    contentItem: Text {
        leftPadding: 10
        rightPadding: 24

        text: root.displayText
        font: root.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Icon {
        x: root.width - width - 6
        y: (root.height - height) / 2

        rotation: 90
        name: "chevron"
        color: Theme.mutedText
    }

    background: Rectangle {
        radius: Theme.radius
        color: root.hovered ? Theme.controlHovered : Theme.control
        border.color: root.visualFocus ? Theme.accent : Theme.border
    }

    delegate: ItemDelegate {
        id: option

        required property int index

        width: ListView.view.width
        padding: 7

        highlighted: root.highlightedIndex === index
        text: root.textAt(index)

        contentItem: Text {
            leftPadding: 3

            text: option.text
            font: root.font
            color: Theme.text
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: 4
            color: option.highlighted ? Theme.controlHovered : "transparent"
        }
    }

    popup: Popup {
        y: root.height
        width: root.width
        height: Math.min(implicitHeight,
                         root.Window.height - topMargin - bottomMargin)
        topMargin: 6
        bottomMargin: 6
        padding: 4

        contentItem: ListView {
            implicitHeight: contentHeight
            clip: true
            model: root.delegateModel
            currentIndex: root.highlightedIndex
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {}
        }

        background: Rectangle {
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.border
        }
    }
}
