import QtQuick
import QtQuick.Controls.Basic

// Tree of entries with their examples nested. Entries with a single example
// have no nested items.
Flickable {
    id: root

    property var entries: []
    property string currentFile

    // Entries expanded or collapsed by the user, by name. By default only the
    // current one is expanded.
    property var expanded: ({})

    signal exampleSelected(string file)

    function isCurrent(entry: var): bool {
        return entry.examples.some(example => example.file === currentFile)
    }

    function setExpanded(entry: var, isExpanded: bool) {
        expanded = Object.assign({}, expanded, { [entry.name]: isExpanded })
    }

    contentHeight: column.height
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    ScrollBar.vertical: ScrollBar {}

    component MenuItem: ItemDelegate {
        id: menuItem

        property bool current: false
        property bool nested: false
        property bool hasNested: false

        width: column.width
        implicitHeight: nested ? 25 : 28
        leftPadding: nested ? 30 : 26
        rightPadding: 6
        topPadding: 0
        bottomPadding: 0

        contentItem: Label {
            text: menuItem.text
            color: menuItem.current ? Theme.accent
                 : menuItem.nested ? Theme.mutedText : Theme.text
            font.weight: menuItem.current ? Font.DemiBold : Font.Normal
            font.pixelSize: menuItem.nested ? 12 : Theme.fontSize
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: Theme.radius
            color: menuItem.current && (menuItem.nested || !menuItem.hasNested)
                   ? Qt.alpha(Theme.accent, 0.15)
                   : menuItem.hovered ? Theme.controlHovered : "transparent"
            border.color: Theme.accent
            border.width: menuItem.visualFocus ? 1 : 0
        }
    }

    Column {
        id: column

        width: root.width - 10

        Repeater {
            model: root.entries

            Column {
                id: entryItem

                required property var modelData
                required property int index

                readonly property bool hasNested: modelData.examples.length > 1
                readonly property bool isExpanded: hasNested
                    && (root.expanded[modelData.name] ?? root.isCurrent(modelData))

                width: column.width

                Label {
                    visible: entryItem.index === 0
                             || root.entries[entryItem.index - 1].group
                                !== entryItem.modelData.group

                    text: entryItem.modelData.group.toUpperCase()
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.8
                    color: Theme.mutedText
                    leftPadding: 8
                    topPadding: entryItem.index === 0 ? 0 : 12
                    bottomPadding: 4
                }

                MenuItem {
                    objectName: `entry:${entryItem.modelData.name}`

                    text: entryItem.modelData.name
                    current: root.isCurrent(entryItem.modelData)
                    hasNested: entryItem.hasNested

                    onClicked: {
                        if (current) {
                            root.setExpanded(entryItem.modelData, !entryItem.isExpanded)
                            return
                        }

                        root.expanded = {}
                        root.exampleSelected(entryItem.modelData.examples[0].file)
                    }

                    IconButton {
                        x: 2
                        anchors.verticalCenter: parent.verticalCenter

                        visible: entryItem.hasNested
                        iconName: "chevron"
                        rotation: entryItem.isExpanded ? 90 : 0
                        Accessible.name: "Show examples"

                        onClicked: root.setExpanded(entryItem.modelData,
                                                    !entryItem.isExpanded)
                    }
                }

                Repeater {
                    model: entryItem.isExpanded ? entryItem.modelData.examples : []

                    MenuItem {
                        required property var modelData

                        objectName: `example:${modelData.file}`

                        nested: true
                        text: modelData.title
                        current: modelData.file === root.currentFile

                        onClicked: root.exampleSelected(modelData.file)
                    }
                }
            }
        }
    }
}
