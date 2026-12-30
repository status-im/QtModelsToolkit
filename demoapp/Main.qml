import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

import QtModelsToolkitDemo

ApplicationWindow {
    id: root

    property string currentFile: catalog.entries[0].examples[0].file

    readonly property var currentEntry: catalog.entries.find(
        entry => entry.examples.some(example => example.file === currentFile))
    readonly property var currentExample: currentEntry.examples.find(
        example => example.file === currentFile)

    width: 1280
    height: 860
    minimumWidth: 960
    minimumHeight: 640

    visible: true
    title: "QtModelsToolkit Demo"
    color: Theme.window
    font.pixelSize: Theme.fontSize

    // used by controls that are not customized
    palette {
        window: Theme.window
        windowText: Theme.text
        base: Theme.surface
        text: Theme.text
        button: Theme.control
        buttonText: Theme.text
        mid: Theme.mutedText
        dark: Theme.mutedText
        highlight: Theme.accent
        highlightedText: Theme.accentText
        toolTipBase: Theme.surface
        toolTipText: Theme.text
    }

    Catalog {
        id: catalog
    }

    Rectangle {
        id: toolTipBackground

        radius: Theme.radius
        color: Theme.surface
        border.color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // the instance shared by all attached tooltips
        Component.onCompleted: ToolTip.toolTip.background = toolTipBackground

        Rectangle {
            Layout.preferredWidth: 214
            Layout.fillHeight: true

            color: Theme.sidebar

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                anchors.rightMargin: 0
                spacing: 12

                RowLayout {
                    Layout.rightMargin: 10

                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 8

                        text: "QtModelsToolkit"
                        font.pixelSize: 15
                        font.weight: Font.Bold
                    }

                    IconButton {
                        objectName: "themeButton"

                        iconName: Theme.dark ? "sun" : "moon"
                        toolTip: Theme.dark ? "Light theme" : "Dark theme"

                        onClicked: Theme.dark = !Theme.dark
                    }
                }

                NavigationMenu {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    entries: catalog.entries
                    currentFile: root.currentFile

                    onExampleSelected: file => root.currentFile = file
                }
            }
        }

        ColumnLayout {
            Layout.margins: 16
            Layout.topMargin: 12
            Layout.bottomMargin: 12
            spacing: 6

            RowLayout {
                spacing: 10

                Label {
                    Layout.alignment: Qt.AlignBaseline

                    text: root.currentEntry.name
                    font.pixelSize: 21
                    font.weight: Font.Bold
                }

                Label {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignBaseline

                    text: root.currentExample.title
                    font.pixelSize: 15
                    color: Theme.mutedText
                    elide: Text.ElideRight
                }
            }

            Loader {
                id: loader

                objectName: "exampleLoader"

                Layout.fillWidth: true
                Layout.fillHeight: true

                source: Qt.resolvedUrl(`examples/${root.currentFile}.qml`)

                onLoaded: item.file = source
            }
        }
    }
}
