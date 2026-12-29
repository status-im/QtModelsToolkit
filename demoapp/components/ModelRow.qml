import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Delegate used by ModelPanel to present a single row of any model.
Item {
    id: root

    required property int index
    required property var model

    // ModelPanel holding the row, provides the configuration. The type is not
    // specified because types referring to each other are not supported in Qt 6.8.
    required property var panel

    readonly property var title: model[panel.titleRole]
    readonly property bool highlighted: panel.isHighlighted(index)
    readonly property bool held: dragArea.drag.active

    // makes visible if the delegate was kept or created again
    property int instance

    Component.onCompleted: {
        instance = panel.nextInstance()

        // The list view needs the final height right after the creation,
        // otherwise animated rows end up in wrong positions.
        tags.forceLayout()
        layout.forceLayout()
    }

    width: ListView.view.width
    height: content.implicitHeight

    z: held ? 1 : 0

    Rectangle {
        id: content

        width: root.width
        height: root.height
        implicitHeight: layout.implicitHeight + 8

        radius: Theme.radius
        color: Theme.rowColor(root.panel.colorRole
                              ? root.model[root.panel.colorRole] : undefined)
        border.color: root.highlighted || root.held ? Theme.accent : "transparent"
        border.width: 2

        // follows the mouse independently of the position of the delegate
        states: State {
            when: root.held

            ParentChange {
                target: content
                parent: root.ListView.view
            }
        }

        TapHandler {
            enabled: root.panel.clickable
            onTapped: root.panel.rowClicked(root.index)
        }

        HoverHandler {
            enabled: root.panel.clickable
            cursorShape: Qt.PointingHandCursor
        }

        Rectangle {
            visible: root.panel.markerRole
            x: 2
            y: 2
            width: 4
            height: parent.height - 4
            radius: 2

            color: root.panel.markerColor(root.model[root.panel.markerRole])
        }

        Column {
            id: layout

            x: root.panel.markerRole ? 10 : 6
            y: 4
            width: parent.width - x - 4
            spacing: 2

            RowLayout {
                width: parent.width
                height: 22
                spacing: 0

                Icon {
                    Layout.rightMargin: 4

                    visible: root.panel.movable
                    name: "drag"
                    color: Theme.mutedText

                    MouseArea {
                        id: dragArea

                        objectName: "dragArea"

                        anchors.fill: parent
                        anchors.margins: -4

                        cursorShape: Qt.SizeVerCursor
                        preventStealing: true

                        drag.target: content
                        drag.axis: Drag.YAxis

                        onPositionChanged: mouse => {
                            if (drag.active)
                                root.panel.dragRow(
                                    root.index, mapToItem(content, mouse.x, mouse.y).y
                                    + content.y)
                        }
                    }
                }

                Label {
                    Layout.minimumWidth: 20
                    Layout.rightMargin: 4

                    text: root.index
                    color: Theme.mutedText
                    font.pixelSize: Theme.smallFontSize
                    horizontalAlignment: Text.AlignHCenter
                }

                Label {
                    Layout.fillWidth: true

                    text: root.title ?? "undefined"
                    textFormat: Text.PlainText
                    font.weight: Font.Medium
                    font.italic: root.title === undefined
                    elide: Text.ElideRight
                }

                Label {
                    Layout.rightMargin: 4

                    visible: root.panel.showInstances
                    text: `#${root.instance}`
                    color: Theme.mutedText
                    font.pixelSize: Theme.smallFontSize

                    HoverHandler {
                        id: instanceHoverHandler
                    }

                    ToolTip.text: "Number of the delegate's instance."
                                  + " Changes when the delegate is created again."
                    ToolTip.visible: instanceHoverHandler.hovered
                    ToolTip.delay: 500
                }

                Repeater {
                    model: root.panel.actions

                    IconButton {
                        required property var modelData

                        iconName: modelData.icon
                        toolTip: modelData.toolTip

                        onClicked: modelData.trigger(root.index)
                    }
                }
            }

            Flow {
                id: tags

                x: 4
                width: parent.width - x
                bottomPadding: 2

                visible: root.panel.roles.length > 0
                spacing: 4

                Repeater {
                    model: root.panel.roles

                    RoleTag {
                        required property string modelData

                        width: Math.min(implicitWidth, parent.width)

                        role: modelData
                        value: root.model[modelData]
                        editable: modelData in root.panel.roleEditors

                        onClicked: root.panel.roleEditors[modelData](root.index)
                    }
                }
            }

            Loader {
                // available for the loaded component
                readonly property int row: root.index
                readonly property var rowModel: root.model

                x: 4
                width: parent.width - x

                visible: root.panel.rowContent
                sourceComponent: root.panel.rowContent
            }
        }
    }
}
