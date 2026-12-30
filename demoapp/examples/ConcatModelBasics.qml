import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    // row of the ConcatModel selected by clicking on any list
    property int selectedRow: -1

    description: "Rows of two models with partially different roles are exposed"
                 + " as a single list. An additional marker role tells where"
                 + " the row comes from, here it's used to create sections."
    hint: "click on any row to see the corresponding one in the other model,"
          + " drag or edit rows of the sources, use controls placed in the"
          + " section headers."

    log: SignalLog {
        model: concatModel
        title: "Signals of ConcatModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: fruits

        initialItems: [
            { name: "Apple" }, { name: "Banana" }, { name: "Cherry" }
        ]
        createItem: number => ({ name: `Fruit ${number}` })
    }

    DemoListModel {
        id: vegetables

        initialItems: [
            { name: "Carrot", price: 3 }, { name: "Potato", price: 2 }
        ]
        createItem: number => ({ name: `Vegetable ${number}`, price: number })
    }

    //! [snippet]
    ConcatModel {
        id: concatModel

        sources: [
            SourceModel {
                model: fruits
                markerRoleValue: "Fruits"
            },
            SourceModel {
                model: vegetables
                markerRoleValue: "Vegetables"
            }
        ]

        markerRoleName: "category"

        // roles are fixed regardless of the initial content of the sources
        expectedRoles: ["name", "price"]
    }
    //! [snippet]

    component FoodPanel: SourcePanel {
        colorRole: "name"
        clickable: true

        isHighlighted: row => root.selectedRow !== -1
            && concatModel.sourceModel(root.selectedRow) === model
            && concatModel.sourceModelRow(root.selectedRow) === row

        onRowClicked: row => {
            root.selectedRow = concatModel.fromSourceRow(model, row)
            root.log.add("fromSourceRow", `(${title}, ${row}) -> ${root.selectedRow}`)
        }
    }

    // the selection is dropped when rows are changing
    Connections {
        target: concatModel

        function onRowsInserted() { root.selectedRow = -1 }
        function onRowsRemoved() { root.selectedRow = -1 }
        function onRowsMoved() { root.selectedRow = -1 }
    }

    FoodPanel {
        title: "Fruits"
        model: fruits
    }

    FoodPanel {
        title: "Vegetables"
        model: vegetables
        roles: ["price"]
        roleEditors: ({
            price: row => vegetables.setProperty(row, "price",
                                                 vegetables.get(row).price + 1)
        })
    }

    FlowArrow {}

    ModelPanel {
        id: concatPanel

        readonly property var categories: ["Fruits", "Vegetables"]

        title: "ConcatModel"
        demonstrated: true
        model: concatModel
        roles: ["category", "price"]
        colorRole: "name"
        markerRole: "category"
        markerColor: value => Theme.markers[categories.indexOf(value)] ?? "transparent"
        clickable: true
        isHighlighted: row => row === root.selectedRow

        section.property: "category"
        section.delegate: Item {
            id: sectionItem

            required property string section

            width: ListView.view.width
            height: 34

            Label {
                anchors.verticalCenter: parent.verticalCenter

                text: sectionItem.section
                font.weight: Font.DemiBold
                color: concatPanel.markerColor(sectionItem.section)
            }

            DemoButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter

                text: "Append"
                implicitHeight: 22

                onClicked: {
                    const source = sectionItem.section === "Fruits" ? fruits
                                                                    : vegetables
                    source.insertItems(source.count)
                }
            }
        }

        onRowClicked: row => {
            root.selectedRow = row
            root.log.add("sourceModelRow",
                         `(${row}) -> ${concatModel.sourceModelRow(row)}`)
        }
    }
}
