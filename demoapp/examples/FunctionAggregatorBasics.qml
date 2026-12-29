import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "A single value is computed from all rows by a function called"
                 + " for every row with the value accumulated so far and the"
                 + " value of the role. It's updated after every change of the"
                 + " model."
    hint: "click on balances to change them, append and remove rows. The value"
          + " isn't computed again when rows are only moved, so the function"
          + " shouldn't depend on their order."

    log: SignalLog {
        title: "Signals of aggregators"
    }

    DemoListModel {
        id: tokens

        initialItems: [
            { name: "SNT", balance: 4 }, { name: "ETH", balance: 14 },
            { name: "ZRX", balance: 24 }
        ]
        createItem: number => ({ name: `T${number}`, balance: number })
    }

    //! [snippet]
    FunctionAggregator {
        id: highestBalance

        model: tokens
        roleName: "balance"
        initialValue: 0
        aggregateFunction: (result, value) => Math.max(result, value)

        onValueChanged: root.log.add("valueChanged", `highest balance: ${value}`)
    }

    FunctionAggregator {
        id: names

        model: tokens
        roleName: "name"
        initialValue: []
        aggregateFunction: (result, value) => [...result, value].sort()

        onValueChanged: root.log.add("valueChanged", `names: ${value}`)
    }

    FunctionAggregator {
        id: bigBalancesCount

        model: tokens
        roleName: "balance"
        initialValue: 0
        aggregateFunction: (result, value) => value >= 10 ? result + 1 : result

        onValueChanged: root.log.add("valueChanged", `balances >= 10: ${value}`)
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: tokens
        roles: ["balance"]
        roleEditors: ({
            balance: row => tokens.setProperty(
                row, "balance", (tokens.get(row).balance + 5) % 30)
        })
        colorRole: "name"
    }

    FlowArrow {}

    InfoPanel {
        title: "FunctionAggregator"
        demonstrated: true

        info: ({
            "Highest balance": highestBalance.value,
            "Names": names.value.join(", "),
            "Balances >= 10": bigBalancesCount.value
        })
    }
}
