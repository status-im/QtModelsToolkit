import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "A persistent index points always at the same row, no matter"
                 + " how other rows are inserted, removed or moved. It becomes"
                 + " invalid when the row is removed."
    hint: "click on a row to remember it, then drag it, insert rows above and"
          + " finally remove it. The number of the row remembered at the same"
          + " time quickly becomes outdated."

    log: SignalLog {
        model: tasks
        title: "Signals of ListModel"
    }

    DemoListModel {
        id: tasks

        initialItems: [
            { name: "Buy milk" }, { name: "Call mom" }, { name: "Pay bills" },
            { name: "Read a book" }
        ]
        createItem: number => ({ name: `Task ${number}` })
    }

    //! [snippet]
    property var persistentIndex
    property int rememberedRow: -1

    // the index is updated by the model, but with no notification
    property int currentRow: -1

    function remember(row: int) {
        persistentIndex = ModelQuery.persistentIndex(tasks, row)
        rememberedRow = row
        updateCurrentRow()
    }

    function updateCurrentRow() {
        currentRow = persistentIndex?.valid ? persistentIndex.row : -1
    }
    //! [snippet]

    Connections {
        target: tasks

        function onRowsInserted() { root.updateCurrentRow() }
        function onRowsRemoved() { root.updateCurrentRow() }
        function onRowsMoved() { root.updateCurrentRow() }
    }

    SourcePanel {
        id: sourcePanel

        title: "ListModel"
        model: tasks
        colorRole: "name"
        clickable: true
        isHighlighted: row => row === root.currentRow

        onRowClicked: row => root.remember(row)
    }

    FlowArrow {}

    InfoPanel {
        title: "ModelQuery.persistentIndex"
        demonstrated: true

        info: root.rememberedRow === -1
            ? { "Click on a row to remember it": "" }
            : {
                "Remembered row number": root.rememberedRow,
                "persistentIndex.valid": root.currentRow !== -1,
                "persistentIndex.row": root.currentRow,
                "Name of the row": root.currentRow === -1 ? "-"
                    : sourcePanel.count && tasks.get(root.currentRow).name
            }
    }
}
