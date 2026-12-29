import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "The order of rows can be changed in the proxy without"
                 + " modifying the source model. As long as the proxy is"
                 + " synced, it follows moves of the source. The first move in"
                 + " the proxy makes the order independent."
    hint: "drag rows of the source, then rows of the proxy, and again the ones"
          + " of the source. Insertions, removals and edits are still"
          + " reflected. Restore the original order with syncOrder()."

    log: SignalLog {
        model: movableModel
        title: "Signals of MovableModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: tasks

        initialItems: [
            { name: "Buy milk" }, { name: "Call mom" }, { name: "Fix the bike" },
            { name: "Pay bills" }, { name: "Read a book" }, { name: "Water plants" }
        ]
        createItem: number => ({ name: `Task ${number}` })
    }

    //! [snippet]
    MovableModel {
        id: movableModel

        sourceModel: tasks
    }

    // position of every row in the source model
    property list<int> order

    function updateOrder() {
        order = movableModel.order()
    }
    //! [snippet]

    Connections {
        target: movableModel

        function onRowsInserted() { root.updateOrder() }
        function onRowsRemoved() { root.updateOrder() }
        function onRowsMoved() { root.updateOrder() }
        function onLayoutChanged() { root.updateOrder() }
        function onModelReset() { root.updateOrder() }
        function onSyncedChanged() {
            root.updateOrder()
            root.log.add("syncedChanged", movableModel.synced)
        }
    }

    SourcePanel {
        title: "ListModel"
        model: tasks
        colorRole: "name"
    }

    FlowArrow {}

    ModelPanel {
        title: "MovableModel"
        demonstrated: true
        model: movableModel
        colorRole: "name"
        movable: true
        info: ({
            "synced": movableModel.synced,
            "order()": root.order.join(", ")
        })
        showInstances: true

        onMoveRequested: (from, to) => movableModel.move(from, to)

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

        DemoButton {
            text: "Move first 2 to the end"
            enabled: tasks.count > 2
            onClicked: movableModel.move(0, tasks.count - 2, 2)
        }
    }
}
