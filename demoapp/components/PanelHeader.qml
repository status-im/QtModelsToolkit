import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: root

    property string kind
    property string title
    property string details
    property bool demonstrated: false

    spacing: 1

    Label {
        text: root.kind.toUpperCase()
        font.pixelSize: 10
        font.weight: Font.DemiBold
        font.letterSpacing: 0.8
        color: root.demonstrated ? Theme.accent : Theme.mutedText
    }

    RowLayout {
        Label {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignBaseline

            text: root.title
            font.pixelSize: 15
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        Label {
            Layout.alignment: Qt.AlignBaseline

            text: root.details
            color: Theme.mutedText
            font.pixelSize: Theme.smallFontSize
        }
    }
}
