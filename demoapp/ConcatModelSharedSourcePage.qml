import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import QtModelsToolkit 1.0
import QtModelsToolkitDemo 1.0
import SortFilterProxyModel 0.2

// Presents ConcatModel with a single source model attached multiple times,
// directly or via other proxies.
Item {
    id: root

    // instance of one of the variants defined below
    property ConcatModel concatModel

    readonly property var sectionColors: ["#1f77b4", "#d95f02", "#2a9d5c"]

    function createConcatModel() {
        const previousModel = root.concatModel

        root.concatModel = variants[variantComboBox.currentIndex].component
            .createObject(root)

        if (previousModel)
            previousModel.destroy()

        signalsModel.clear()
        contentCopy.initialize()
    }

    function random(max) {
        return Math.floor(Math.random() * max)
    }

    function randomOperation() {
        const count = source.count

        if (count < 3) {
            source.insertItems(random(count + 1), 2)
            return
        }

        const operations = [
            () => source.insertItems(random(count + 1), 1 + random(2)),
            () => source.removeItems(random(count - 1), 1 + random(2)),
            () => source.moveItems(random(count), random(count)),
            () => source.moveItems(random(count - 1), random(count - 1), 2),
            () => source.edit(random(count)),
            () => source.shuffle(false),
            () => source.shuffle(true),
            () => source.reset(3 + random(5))
        ]

        // prevents the model from growing endlessly
        operations[count > 12 ? 1 : random(operations.length)]()
    }

    DemoSourceModel {
        id: source

        Component.onCompleted: reset(6)
    }

    component BaseConcatModel: ConcatModel {
        markerRoleName: "attachment"
        propagateResets: propagateResetsCheckBox.checked
    }

    readonly property var variants: [
        { name: "The same model, 3 times", component: directVariant },
        { name: "Two simple proxies", component: simpleProxiesVariant },
        { name: "Two filters: even and odd", component: filtersVariant },
        { name: "Sorted: ascending and descending", component: sortersVariant },
        { name: "Mixed: directly, simple proxy, sorted", component: mixedVariant }
    ]

    Component {
        id: directVariant

        BaseConcatModel {
            sources: [
                SourceModel {
                    model: source
                    markerRoleValue: "1. source model"
                },
                SourceModel {
                    model: source
                    markerRoleValue: "2. source model"
                },
                SourceModel {
                    model: source
                    markerRoleValue: "3. source model"
                }
            ]
        }
    }

    Component {
        id: simpleProxiesVariant

        BaseConcatModel {
            sources: [
                SourceModel {
                    model: RolesRenamingModel { sourceModel: source }
                    markerRoleValue: "1. simple proxy"
                },
                SourceModel {
                    model: RolesRenamingModel { sourceModel: source }
                    markerRoleValue: "2. simple proxy"
                }
            ]
        }
    }

    Component {
        id: filtersVariant

        BaseConcatModel {
            expectedRoles: ["name", "number", "even"]

            sources: [
                SourceModel {
                    model: SortFilterProxyModel {
                        sourceModel: source
                        filters: ValueFilter { roleName: "even"; value: true }
                    }
                    markerRoleValue: "1. even numbers"
                },
                SourceModel {
                    model: SortFilterProxyModel {
                        sourceModel: source
                        filters: ValueFilter { roleName: "even"; value: false }
                    }
                    markerRoleValue: "2. odd numbers"
                }
            ]
        }
    }

    Component {
        id: sortersVariant

        BaseConcatModel {
            expectedRoles: ["name", "number", "even"]

            sources: [
                SourceModel {
                    model: SortFilterProxyModel {
                        sourceModel: source
                        sorters: RoleSorter { roleName: "number" }
                    }
                    markerRoleValue: "1. ascending"
                },
                SourceModel {
                    model: SortFilterProxyModel {
                        sourceModel: source
                        sorters: RoleSorter {
                            roleName: "number"
                            sortOrder: Qt.DescendingOrder
                        }
                    }
                    markerRoleValue: "2. descending"
                }
            ]
        }
    }

    Component {
        id: mixedVariant

        BaseConcatModel {
            expectedRoles: ["name", "number", "even"]

            sources: [
                SourceModel {
                    model: source
                    markerRoleValue: "1. source model"
                },
                SourceModel {
                    model: RolesRenamingModel { sourceModel: source }
                    markerRoleValue: "2. simple proxy"
                },
                SourceModel {
                    model: SortFilterProxyModel {
                        sourceModel: source
                        sorters: RoleSorter { roleName: "number" }
                    }
                    markerRoleValue: "3. sorted"
                }
            ]
        }
    }

    // Copy of the ConcatModel's content maintained only by ranges provided in
    // signals. It must be always the same as the model's content.
    QtObject {
        id: contentCopy

        property var names: []
        property bool inSync: true

        function nameAt(row) {
            return ModelQuery.get(root.concatModel, row, "name")
        }

        function modelContent() {
            const content = []

            for (let i = 0; i < root.concatModel.rowCount(); i++)
                content.push(nameAt(i))

            return content
        }

        function initialize() {
            names = modelContent()
            inSync = true
        }

        function insert(first, last) {
            for (let i = first; i <= last; i++)
                names.splice(i, 0, nameAt(i))
        }

        function remove(first, last) {
            names.splice(first, last - first + 1)
        }

        function move(first, last, destination) {
            const count = last - first + 1
            const moved = names.splice(first, count)
            names.splice(destination > first ? destination - count : destination,
                         0, ...moved)
        }

        function update(first, last) {
            for (let i = first; i <= last; i++)
                names[i] = nameAt(i)
        }

        // called when the operation on the source is completed
        function check() {
            inSync = JSON.stringify(names) === JSON.stringify(modelContent())
        }
    }

    ListModel {
        id: signalsModel

        function add(text) {
            append({ text })

            if (count > 200)
                remove(0, count - 200)

            Qt.callLater(contentCopy.check)
            Qt.callLater(signalsListView.positionViewAtEnd)
        }
    }

    Connections {
        target: root.concatModel

        function onRowsInserted(parent, first, last) {
            contentCopy.insert(first, last)
            signalsModel.add(`rowsInserted: ${first}-${last}`)
        }

        function onRowsRemoved(parent, first, last) {
            contentCopy.remove(first, last)
            signalsModel.add(`rowsRemoved: ${first}-${last}`)
        }

        function onRowsMoved(parent, first, last, destinationParent, destination) {
            contentCopy.move(first, last, destination)
            signalsModel.add(`rowsMoved: ${first}-${last} to ${destination}`)
        }

        function onDataChanged(topLeft, bottomRight) {
            contentCopy.update(topLeft.row, bottomRight.row)
            signalsModel.add(`dataChanged: ${topLeft.row}-${bottomRight.row}`)
        }

        function onLayoutChanged() {
            contentCopy.names = contentCopy.modelContent()
            signalsModel.add("layoutChanged")
        }

        function onModelReset() {
            contentCopy.names = contentCopy.modelContent()
            signalsModel.add("modelReset")
        }
    }

    Timer {
        interval: 700
        repeat: true
        running: autoCheckBox.checked

        onTriggered: root.randomOperation()
    }

    component Header: Label {
        font.bold: true
        font.pixelSize: 17
    }

    component AnimatedListView: ListView {
        clip: true
        spacing: 4

        ScrollBar.vertical: ScrollBar {}

        add: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 250 }
        }
        remove: Transition {
            NumberAnimation { property: "opacity"; to: 0; duration: 250 }
        }
        move: Transition {
            NumberAnimation { property: "y"; duration: 250 }
            NumberAnimation { property: "opacity"; to: 1; duration: 250 }
        }
        displaced: Transition {
            NumberAnimation { property: "y"; duration: 250 }
            NumberAnimation { property: "opacity"; to: 1; duration: 250 }
        }
    }

    // the same number has the same color in both views
    component ItemBackground: Rectangle {
        property int number

        radius: 4
        color: Qt.hsla((number * 0.381966) % 1, 0.65, 0.85, 1)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Source attached as:"
            }

            ComboBox {
                id: variantComboBox

                objectName: "variantComboBox"

                Layout.preferredWidth: 320

                model: root.variants.map(variant => variant.name)

                onCurrentIndexChanged: root.createConcatModel()
                Component.onCompleted: root.createConcatModel()
            }

            CheckBox {
                id: propagateResetsCheckBox

                text: "propagateResets"
            }

            CheckBox {
                id: sectionsCheckBox

                objectName: "sectionsCheckBox"

                text: "sections"
                checked: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true

            spacing: 20

            ColumnLayout {
                Layout.preferredWidth: 1
                Layout.fillWidth: true
                Layout.fillHeight: true

                Header {
                    text: `Source (${source.count})`
                }

                AnimatedListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    model: source

                    delegate: ItemBackground {
                        id: sourceDelegate

                        required property int index
                        required property string name

                        required number

                        width: ListView.view.width
                        height: 34

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            spacing: 0

                            Label {
                                Layout.fillWidth: true

                                text: `${sourceDelegate.index}: ${sourceDelegate.name}`
                                color: "black"
                                elide: Text.ElideRight
                            }

                            Repeater {
                                model: [
                                    {
                                        text: "↑", tip: "Move up",
                                        action: row => source.moveItems(row, row - 1)
                                    },
                                    {
                                        text: "↓", tip: "Move down",
                                        action: row => source.moveItems(row, row + 1)
                                    },
                                    {
                                        text: "+", tip: "Insert before",
                                        action: row => source.insertItems(row)
                                    },
                                    {
                                        text: "✎", tip: "Edit",
                                        action: row => source.edit(row)
                                    },
                                    {
                                        text: "✕", tip: "Remove",
                                        action: row => source.removeItems(row)
                                    }
                                ]

                                delegate: Label {
                                    required property var modelData

                                    Layout.preferredWidth: 24
                                    Layout.fillHeight: true

                                    text: modelData.text
                                    color: "black"
                                    font.bold: mouseArea.containsMouse
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter

                                    ToolTip.text: modelData.tip
                                    ToolTip.visible: mouseArea.containsMouse
                                    ToolTip.delay: 500

                                    MouseArea {
                                        id: mouseArea

                                        anchors.fill: parent
                                        hoverEnabled: true

                                        onClicked: modelData.action(
                                                       sourceDelegate.index)
                                    }
                                }
                            }
                        }
                    }
                }

                Flow {
                    Layout.fillWidth: true

                    spacing: 4

                    Button {
                        text: "Append"
                        onClicked: source.insertItems(source.count)
                    }
                    Button {
                        text: "Insert 3 in the middle"
                        onClicked: source.insertItems(
                                       Math.floor(source.count / 2), 3)
                    }
                    Button {
                        text: "Remove first 2"
                        enabled: source.count >= 2
                        onClicked: source.removeItems(0, 2)
                    }
                    Button {
                        text: "Move first 2 to the end"
                        enabled: source.count > 2
                        onClicked: source.moveItems(0, source.count - 2, 2)
                    }
                    Button {
                        text: "Shuffle"
                        enabled: source.count > 0
                        onClicked: source.shuffle()
                    }
                    Button {
                        text: "Shuffle and drop one"
                        enabled: source.count > 0
                        onClicked: source.shuffle(true)
                    }
                    Button {
                        text: "Reset"
                        onClicked: source.reset(6)
                    }
                    Button {
                        text: "Reset to empty"
                        onClicked: source.reset(0)
                    }
                    Button {
                        text: "Random operation"
                        onClicked: root.randomOperation()
                    }
                    CheckBox {
                        id: autoCheckBox

                        text: "automatically"
                    }
                }
            }

            ColumnLayout {
                Layout.preferredWidth: 1
                Layout.fillWidth: true
                Layout.fillHeight: true

                Header {
                    text: `ConcatModel (${concatListView.count})`
                }

                AnimatedListView {
                    id: concatListView

                    objectName: "concatListView"

                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    model: root.concatModel

                    section.property: sectionsCheckBox.checked ? "attachment" : ""
                    section.delegate: Label {
                        required property string section

                        topPadding: 8
                        bottomPadding: 4

                        text: section
                        font.bold: true
                        color: root.sectionColors[parseInt(section) - 1]
                    }

                    delegate: ItemBackground {
                        id: concatDelegate

                        required property int index
                        required property string name
                        required property string attachment

                        required number

                        width: ListView.view.width
                        height: 26

                        Rectangle {
                            width: 5
                            height: parent.height
                            color: root.sectionColors[
                                       parseInt(concatDelegate.attachment) - 1]
                        }

                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            x: 14

                            text: `${concatDelegate.index}: ${concatDelegate.name}`
                            color: "black"
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.preferredWidth: 200
                Layout.fillWidth: false
                Layout.fillHeight: true

                Header {
                    text: "Emitted signals"
                }

                ListView {
                    id: signalsListView

                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    clip: true
                    model: signalsModel

                    ScrollBar.vertical: ScrollBar {}

                    delegate: Label {
                        required text
                    }
                }

                Button {
                    text: "Clear"
                    onClicked: signalsModel.clear()
                }

                Label {
                    objectName: "syncLabel"

                    Layout.fillWidth: true

                    wrapMode: Text.Wrap
                    font.bold: true
                    color: contentCopy.inSync ? "green" : "red"
                    text: contentCopy.inSync
                          ? "✓ Copy based on signals is in sync"
                          : "✗ Copy based on signals is out of sync"
                }
            }
        }
    }
}
