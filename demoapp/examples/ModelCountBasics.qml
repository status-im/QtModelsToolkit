import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    description: "ModelCount is attached to any model and provides its number of"
                 + " rows as a property. In contrast to rowCount(), a binding"
                 + " using it is evaluated again when the number changes."
    hint: "append, remove or check off tasks by clicking on the framed role."
          + " The binding based on rowCount() still has the value from the beginning."

    log: SignalLog {
        title: "Signals of ModelCount"
    }

    DemoListModel {
        id: tasks

        initialItems: [
            { name: "Buy milk", done: false }, { name: "Call mom", done: true },
            { name: "Pay bills", done: false }
        ]
        createItem: number => ({ name: `Task ${number}`, done: false })
    }

    //! [snippet]
    SortFilterProxyModel {
        id: remainingTasks

        sourceModel: tasks
        filters: ValueFilter { roleName: "done"; value: false }
    }

    readonly property string summary: remainingTasks.ModelCount.empty
        ? "Everything is done!"
        : `${remainingTasks.ModelCount.count} of ${tasks.ModelCount.count} remaining`

    // not updated, rowCount() is a method and it doesn't notify about changes
    readonly property string brokenSummary:
        `${remainingTasks.rowCount()} of ${tasks.rowCount()} remaining`
    //! [snippet]

    Connections {
        target: remainingTasks.ModelCount

        function onCountChanged() {
            root.log.add("countChanged", remainingTasks.ModelCount.count)
        }

        function onEmptyChanged() {
            root.log.add("emptyChanged", remainingTasks.ModelCount.empty)
        }
    }

    SourcePanel {
        title: "ListModel"
        model: tasks
        roles: ["done"]
        roleEditors: ({
            done: row => tasks.setProperty(row, "done", !tasks.get(row).done)
        })
        colorRole: "name"
    }

    FlowArrow {}

    ModelPanel {
        kind: "Helper proxy"
        title: "Remaining tasks"
        model: remainingTasks
        colorRole: "name"
    }

    FlowArrow {}

    InfoPanel {
        title: "ModelCount"
        demonstrated: true

        info: ({
            "count": remainingTasks.ModelCount.count,
            "empty": remainingTasks.ModelCount.empty,
            "With ModelCount:": root.summary,
            "With rowCount():": root.brokenSummary
        })
    }
}
