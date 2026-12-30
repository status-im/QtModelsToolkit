import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: root

    property SignalLog log

    function colorOf(name: string): color {
        switch (name) {
        case "rowsInserted": return Theme.green
        case "rowsRemoved": return Theme.red
        case "rowsMoved": return Theme.blue
        case "dataChanged": return Theme.orange
        case "layoutChanged":
        case "modelReset": return Theme.purple
        }

        return Theme.accent
    }

    radius: 8
    color: Theme.surface
    border.color: Theme.border

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 4

        RowLayout {
            Label {
                Layout.fillWidth: true

                text: root.log?.title ?? ""
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            DemoButton {
                text: "Clear"
                implicitHeight: 22
                enabled: listView.count > 0
                onClicked: root.log.clear()
            }
        }

        ListView {
            id: listView

            Layout.fillWidth: true
            Layout.fillHeight: true

            clip: true
            model: root.log?.entries ?? null
            boundsBehavior: Flickable.StopAtBounds

            onCountChanged: Qt.callLater(positionViewAtEnd)

            ScrollBar.vertical: ScrollBar {}

            delegate: RowLayout {
                id: entry

                required property string name
                required property string details

                width: ListView.view.width
                spacing: 6

                Label {
                    text: entry.name
                    color: root.colorOf(entry.name)
                    font.pixelSize: Theme.smallFontSize
                    font.weight: Font.Medium
                }

                Label {
                    id: detailsLabel

                    Layout.fillWidth: true

                    text: entry.details
                    textFormat: Text.PlainText
                    font.pixelSize: Theme.smallFontSize
                    elide: Text.ElideRight

                    HoverHandler {
                        id: detailsHoverHandler
                    }

                    ToolTip.text: entry.details
                    ToolTip.visible: detailsHoverHandler.hovered
                                     && detailsLabel.truncated
                    ToolTip.delay: 500
                }
            }

            Label {
                anchors.centerIn: parent

                visible: listView.count === 0
                text: "Nothing yet"
                color: Theme.mutedText
            }
        }

        Label {
            objectName: "consistencyLabel"

            Layout.fillWidth: true

            visible: !!root.log?.checkedRole
            text: root.log?.consistent
                  ? "Content restored from signals matches the model"
                  : "Content restored from signals differs from the model!"
            color: root.log?.consistent ? Theme.green : Theme.red
            font.pixelSize: Theme.smallFontSize
            wrapMode: Text.Wrap
        }
    }
}
