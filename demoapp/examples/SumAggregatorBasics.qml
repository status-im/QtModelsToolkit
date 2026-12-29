import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    description: "SumAggregator calculates the sum of values of the given role"
                 + " and keeps it up to date. It works with any model, also with"
                 + " another proxy, here the filtered one."
    hint: "click on framed roles to change the price or to exclude an item from"
          + " the sum, append and remove rows. Moves don't change the value."

    log: SignalLog {
        title: "Signals of aggregators"
    }

    DemoListModel {
        id: cart

        initialItems: [
            { name: "Bread", price: 5, selected: true },
            { name: "Butter", price: 8.5, selected: true },
            { name: "Cheese", price: 12, selected: false }
        ]
        createItem: number => ({ name: `Product ${number}`, price: number, selected: true })
    }

    //! [snippet]
    SumAggregator {
        id: totalPrice

        model: cart
        roleName: "price"

        onValueChanged: root.log.add("valueChanged", `total: ${value}`)
    }

    SumAggregator {
        id: selectedPrice

        model: SortFilterProxyModel {
            sourceModel: cart
            filters: ValueFilter { roleName: "selected"; value: true }
        }
        roleName: "price"

        onValueChanged: root.log.add("valueChanged", `selected: ${value}`)
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: cart
        roles: ["price", "selected"]
        roleEditors: ({
            price: row => cart.setProperty(row, "price", cart.get(row).price + 1),
            selected: row => cart.setProperty(row, "selected", !cart.get(row).selected)
        })
        colorRole: "name"
    }

    FlowArrow {}

    InfoPanel {
        title: "SumAggregator"
        demonstrated: true

        info: ({
            "Total price": totalPrice.value,
            "Price of selected": selectedPrice.value
        })
    }
}
