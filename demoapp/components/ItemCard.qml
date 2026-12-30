import QtQuick
import QtQuick.Controls.Basic

// Presents an object with properties corresponding to roles of a model.
Rectangle {
    id: root

    property string title
    property var item
    property var roles: []
    property string colorRole: "name"
    property string placeholderText: "Not available"

    readonly property bool available: !!item && roles.length > 0

    width: parent?.width ?? 0
    height: column.height + 20

    radius: Theme.radius
    color: available ? Theme.rowColor(item[colorRole]) : Theme.control

    Column {
        id: column

        x: 10
        y: 10
        width: root.width - 20
        spacing: 6

        Label {
            text: root.title
            font.weight: Font.DemiBold
        }

        Label {
            visible: !root.available
            text: root.placeholderText
            color: Theme.mutedText
        }

        Repeater {
            model: root.available ? root.roles : []

            RoleTag {
                required property string modelData

                role: modelData
                value: root.item?.[modelData]
            }
        }
    }
}
