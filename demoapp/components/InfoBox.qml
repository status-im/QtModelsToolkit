import QtQuick
import QtQuick.Controls.Basic

// Presents values of properties or results of methods, one per line.
Column {
    id: root

    // { name: value }
    property var entries: ({})

    spacing: 4

    Repeater {
        // names are constant in most cases, values are updated without
        // recreating the delegates
        model: Object.keys(root.entries)

        Item {
            id: line

            required property string modelData

            width: root.width
            height: Math.max(nameLabel.implicitHeight, valueLabel.implicitHeight)

            Label {
                id: nameLabel

                width: Math.min(implicitWidth, root.width * 0.7)
                text: line.modelData
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                color: Theme.mutedText
            }

            Label {
                id: valueLabel

                anchors.left: nameLabel.right
                anchors.leftMargin: 8
                anchors.right: parent.right

                text: root.entries[line.modelData] ?? "undefined"
                textFormat: Text.PlainText
                font.weight: Font.Medium
                wrapMode: Text.Wrap
                maximumLineCount: 4
                elide: Text.ElideRight
            }
        }
    }
}
