import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "ModelChangeTracker counts changes of a model. A binding"
                 + " reading rows with ModelQuery is not updated when they"
                 + " change, unless it uses also the revision of the tracker."
    hint: "click on a balance to increase it, append or remove tokens. The"
          + " binding without the tracker was evaluated only once, before the"
          + " model was filled. Changes made when the tracker is disabled are"
          + " not counted."

    log: SignalLog {
        title: "Signals of ModelChangeTracker"
    }

    DemoListModel {
        id: tokens

        initialItems: [
            { name: "ETH", balance: 30 }, { name: "SNT", balance: 50 },
            { name: "DAI", balance: 40 }
        ]
        createItem: number => ({ name: `Token ${number}`, balance: 10 * number })
    }

    //! [snippet]
    ModelChangeTracker {
        id: tracker

        model: tokens
        enabled: enabledCheckBox.checked

        onRevisionChanged: root.log.add("revisionChanged", revision)
    }

    readonly property string highestBalance: {
        tracker.revision // evaluated again on every change
        return findHighestBalance()
    }

    // not updated, reading rows doesn't make the binding depend on them
    readonly property string brokenHighestBalance: findHighestBalance()

    function findHighestBalance() {
        let highest = null

        for (let i = 0; i < tokens.rowCount(); i++) {
            const token = ModelQuery.get(tokens, i)

            if (!highest || token.balance > highest.balance)
                highest = token
        }

        return highest ? `${highest.name}, ${highest.balance}` : "No tokens"
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: tokens
        roles: ["balance"]
        roleEditors: ({
            balance: row => tokens.setProperty(row, "balance",
                                               tokens.get(row).balance + 15)
        })
        colorRole: "name"
    }

    FlowArrow {}

    InfoPanel {
        title: "ModelChangeTracker"
        demonstrated: true

        info: ({
            "revision": tracker.revision,
            "Highest balance, with the tracker:": root.highestBalance,
            "Highest balance, without it:": root.brokenHighestBalance
        })

        DemoCheckBox {
            id: enabledCheckBox

            text: "enabled"
            checked: true
        }

        DemoButton {
            text: "reset()"
            enabled: tracker.revision > 0

            onClicked: tracker.reset()
        }
    }
}
