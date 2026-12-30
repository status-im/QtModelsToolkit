import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

import QtModelsToolkitDemo

// Common layout of all examples: description, models with their controls,
// the most important part of the code and emitted signals.
ColumnLayout {
    id: root

    // what the example shows
    property string description

    // what is worth trying
    property string hint

    property SignalLog log

    // file of the example, source of the displayed code
    property url file

    // models and panels, placed in a row
    default property alias content: stage.data

    spacing: Theme.spacing

    Label {
        Layout.fillWidth: true

        text: root.description
        wrapMode: Text.Wrap
        lineHeight: 1.15
    }

    Label {
        Layout.fillWidth: true

        text: `<b>Try:</b> ${root.hint}`
        textFormat: Text.StyledText
        color: Theme.mutedText
        wrapMode: Text.Wrap
        lineHeight: 1.15
    }

    SplitView {
        Layout.fillWidth: true
        Layout.fillHeight: true

        orientation: Qt.Vertical

        handle: Item {
            implicitHeight: 12

            Rectangle {
                anchors.centerIn: parent
                width: 40
                height: 4
                radius: 2
                color: parent.SplitHandle.hovered || parent.SplitHandle.pressed
                       ? Theme.accent : Theme.border
            }
        }

        Item {
            SplitView.fillHeight: true
            SplitView.minimumHeight: 200

            RowLayout {
                id: stage

                anchors.fill: parent
                spacing: 6
            }
        }

        Item {
            SplitView.preferredHeight: Math.max(170, root.height * 0.28)
            SplitView.minimumHeight: 80

            RowLayout {
                anchors.fill: parent
                spacing: Theme.spacing

                CodeView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 3

                    code: SnippetReader.read(root.file)
                }

                SignalLogView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 2

                    log: root.log
                }
            }
        }
    }
}
