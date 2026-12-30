import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    description: "The source is sorted by the role \"position\" and then wrapped"
                 + " by MovableModel. The user changes the order freely in the"
                 + " proxy, the source is updated only when the order is saved."
    hint: "drag rows of the proxy, save the order and see new positions in the"
          + " source. Changing the sorting is visible in the proxy only when"
          + " it's synced."

    log: SignalLog {
        model: movableModel
        title: "Signals of MovableModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: accounts

        initialItems: [
            { name: "Savings", position: 2 }, { name: "Daily", position: 0 },
            { name: "Travel", position: 3 }, { name: "Business", position: 1 },
            { name: "Emergency", position: 4 }
        ]
        createItem: number => ({ name: `Account ${number}`, position: count })
    }

    //! [snippet]
    SortFilterProxyModel {
        id: sortedModel

        sourceModel: accounts

        sorters: RoleSorter {
            roleName: sortingComboBox.currentText
            sortOrder: descendingCheckBox.checked ? Qt.DescendingOrder
                                                  : Qt.AscendingOrder
        }
    }

    MovableModel {
        id: movableModel

        sourceModel: sortedModel
    }

    function saveOrder() {
        // order() gives rows of the sorted model, they have to be mapped to
        // rows of the source before modifying it, because it changes sorting
        const rows = movableModel.order().map(row => sortedModel.mapToSource(row))

        rows.forEach((row, position) =>
                     accounts.setProperty(row, "position", position))

        movableModel.syncOrder()
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: accounts
        roles: ["position"]
        colorRole: "name"
    }

    FlowArrow {}

    ModelPanel {
        kind: "Helper proxy"
        title: "Sorted model"
        model: sortedModel
        roles: ["position"]
        colorRole: "name"

        DemoComboBox {
            id: sortingComboBox

            width: 110
            model: ["position", "name"]
        }

        DemoCheckBox {
            id: descendingCheckBox

            text: "Descending"
        }
    }

    FlowArrow {}

    ModelPanel {
        title: "MovableModel"
        demonstrated: true
        model: movableModel
        roles: ["position"]
        colorRole: "name"
        movable: true
        info: ({ "synced": movableModel.synced })

        onMoveRequested: (from, to) => movableModel.move(from, to)

        DemoButton {
            text: "Save the order"
            highlighted: enabled
            enabled: !movableModel.synced
                     && sortingComboBox.currentText === "position"
                     && !descendingCheckBox.checked

            onClicked: root.saveOrder()
        }

        DemoButton {
            text: "desyncOrder()"
            enabled: movableModel.synced
            onClicked: movableModel.desyncOrder()
        }

        DemoButton {
            text: "syncOrder()"
            enabled: !movableModel.synced
            onClicked: movableModel.syncOrder()
        }
    }
}
