import QtQuick
import QtQuick.Controls.Basic

// Presents rows of a submodel as a list of tags.
Flow {
    id: root

    property alias model: repeater.model

    // returns a text for the given row of the submodel
    property var textOf: item => item.name

    // returns a color of the frame
    property var frameColorOf: item => "transparent"

    property bool clickable: false

    signal clicked(var item)

    spacing: 4
    bottomPadding: 2

    // the height is needed right after creation, see ModelRow
    Component.onCompleted: forceLayout()

    Repeater {
        id: repeater

        Rectangle {
            id: tag

            required property var model

            implicitWidth: Math.min(label.implicitWidth + 12, root.width)
            implicitHeight: label.implicitHeight + 6
            radius: 4

            color: Qt.alpha(Theme.surface, 0.55)
            border.color: root.frameColorOf(model) ?? "transparent"
            border.width: 2

            Label {
                id: label

                anchors.centerIn: parent
                width: Math.min(implicitWidth, tag.width - 12)

                text: root.textOf(tag.model)
                textFormat: Text.PlainText
                font.pixelSize: Theme.smallFontSize
                elide: Text.ElideRight
            }

            HoverHandler {
                enabled: root.clickable
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                enabled: root.clickable
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: root.clicked(tag.model)
            }
        }
    }
}
