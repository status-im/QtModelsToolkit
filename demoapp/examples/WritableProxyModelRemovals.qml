import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "When a row edited in the proxy is removed from the source, it's"
                 + " by default kept in the proxy as a newly inserted one, so"
                 + " user's changes are not lost. With syncedRemovals it's"
                 + " removed also from the proxy."
    hint: "edit \"Bob\" in both proxies, then remove it from the source. Not"
          + " edited rows are always removed from both."

    log: SignalLog {
        model: keepingModel
        title: "Signals of the first proxy"
        checkedRole: "name"
    }

    DemoListModel {
        id: users

        initialItems: [
            { userId: 1, name: "Alice" }, { userId: 2, name: "Bob" },
            { userId: 3, name: "Carol" }
        ]
        createItem: number => ({ userId: number, name: `User ${number}` })
    }

    //! [snippet]
    WritableProxyModel {
        id: keepingModel

        sourceModel: users
    }

    WritableProxyModel {
        id: syncedModel

        sourceModel: users

        // can be set only once
        syncedRemovals: true
    }
    //! [snippet]

    component WritablePanel: ModelPanel {
        id: panel

        demonstrated: true
        colorRole: "userId"
        info: ({ "dirty": model.dirty })

        actions: [
            {
                icon: "edit",
                toolTip: "Edit",
                trigger: row => panel.model.set(
                    row, { name: `${panel.model.get(row).name}!` })
            },
            {
                icon: "remove",
                toolTip: "Remove",
                trigger: row => panel.model.remove(row)
            }
        ]

        DemoButton {
            text: "revert()"
            enabled: panel.model.dirty
            onClicked: panel.model.revert()
        }
    }

    SourcePanel {
        title: "ListModel"
        model: users
        colorRole: "userId"
    }

    FlowArrow {}

    WritablePanel {
        title: "Default"
        model: keepingModel
    }

    WritablePanel {
        title: "syncedRemovals"
        model: syncedModel
    }
}
