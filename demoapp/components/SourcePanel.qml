import QtQuick

// Panel with a source model that can be modified: rows can be dragged,
// inserted, edited and removed. Expects DemoListModel or DemoSourceModel.
ModelPanel {
    id: root

    kind: "Source model"
    movable: true

    actions: [
        {
            icon: "add",
            toolTip: "Insert a row before",
            trigger: row => root.model.insertItems(row)
        },
        {
            icon: "edit",
            toolTip: "Edit",
            trigger: row => root.model.edit(row)
        },
        {
            icon: "remove",
            toolTip: "Remove",
            trigger: row => root.model.removeItems(row)
        }
    ]

    onMoveRequested: (from, to) => root.model.moveItems(from, to)

    DemoButton {
        text: "Append"
        onClicked: root.model.insertItems(root.model.count)
    }

    DemoButton {
        text: "Shuffle"
        enabled: root.count > 1
        onClicked: root.model.shuffle()
    }

    DemoButton {
        text: "Reset"
        toolTip: "Restore the initial content"
        onClicked: root.model.reset()
    }
}
