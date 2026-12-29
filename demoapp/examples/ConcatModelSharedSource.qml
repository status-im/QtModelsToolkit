import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    // instance of one of the variants defined below
    property ConcatModel concatModel

    readonly property var variants: [
        { name: "Directly, 3 times", component: directVariant },
        { name: "Two simple proxies", component: simpleProxiesVariant },
        { name: "Filters: even and odd", component: filtersVariant },
        { name: "Sorted: up and down", component: sortersVariant },
        { name: "Direct, proxy and sorted", component: mixedVariant }
    ]

    description: "The same model is attached many times, directly or via other"
                 + " proxies. A single operation on the source results then in"
                 + " many changes of ConcatModel, which have to be notified in"
                 + " the right order."
    hint: "run random operations automatically for various attachments."
          + " The list restored only from the emitted signals should always"
          + " match the content of the model. Numbers with # show if delegates"
          + " are kept or recreated, compare resets with and without"
          + " propagateResets."

    log: SignalLog {
        model: root.concatModel
        title: "Signals of ConcatModel"
        checkedRole: "name"
    }

    function createConcatModel(component: Component) {
        const previousModel = concatModel

        concatModel = component.createObject(root)

        if (previousModel)
            previousModel.destroy()

        log.clear()
    }

    function random(max: int): int {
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

    Component.onCompleted: createConcatModel(directVariant)

    DemoSourceModel {
        id: source

        Component.onCompleted: reset()
    }

    Timer {
        interval: 700
        repeat: true
        running: autoCheckBox.checked

        onTriggered: root.randomOperation()
    }

    //! [snippet]
    component BaseConcatModel: ConcatModel {
        markerRoleName: "attachment"
        propagateResets: propagateResetsCheckBox.checked
        expectedRoles: ["name", "number", "even"]
    }

    Component {
        id: directVariant

        BaseConcatModel {
            sources: [
                SourceModel { model: source; markerRoleValue: "1. source" },
                SourceModel { model: source; markerRoleValue: "2. source" },
                SourceModel { model: source; markerRoleValue: "3. source" }
            ]
        }
    }

    Component {
        id: filtersVariant

        BaseConcatModel {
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
    //! [snippet]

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
        id: sortersVariant

        BaseConcatModel {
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
            sources: [
                SourceModel {
                    model: source
                    markerRoleValue: "1. source"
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

    SourcePanel {
        title: "DemoSourceModel"
        model: source
        colorRole: "number"

        DemoButton {
            text: "Clear"
            onClicked: source.reset(0)
        }

        DemoButton {
            text: "Insert 3 in the middle"
            onClicked: source.insertItems(Math.floor(source.count / 2), 3)
        }

        DemoButton {
            text: "Remove first 2"
            enabled: source.count >= 2
            onClicked: source.removeItems(0, 2)
        }

        DemoButton {
            text: "Move first 2 to the end"
            enabled: source.count > 2
            onClicked: source.moveItems(0, source.count - 2, 2)
        }

        DemoButton {
            text: "Shuffle and drop one"
            toolTip: "Both changes notified by a single layoutChanged"
            enabled: source.count > 0
            onClicked: source.shuffle(true)
        }

        DemoButton {
            text: "Random operation"
            onClicked: root.randomOperation()
        }

        DemoCheckBox {
            id: autoCheckBox

            text: "Automatically"
        }
    }

    FlowArrow {}

    ModelPanel {
        id: concatPanel

        title: "ConcatModel"
        demonstrated: true
        model: root.concatModel
        colorRole: "number"
        markerRole: "attachment"
        markerColor: value => Theme.markers[parseInt(value) - 1] ?? "transparent"
        showInstances: true

        section.property: sectionsCheckBox.checked ? "attachment" : ""
        section.delegate: Label {
            required property string section

            topPadding: 6
            bottomPadding: 4

            text: section
            font.weight: Font.DemiBold
            color: concatPanel.markerColor(section)
        }

        DemoComboBox {
            width: 210
            model: root.variants.map(variant => variant.name)

            onActivated: index => root.createConcatModel(root.variants[index].component)
        }

        DemoCheckBox {
            id: propagateResetsCheckBox

            text: "propagateResets"
        }

        DemoCheckBox {
            id: sectionsCheckBox

            text: "Sections"
            checked: true
        }
    }
}
