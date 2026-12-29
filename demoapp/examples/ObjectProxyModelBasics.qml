import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "For every row an object is created from the delegate. Its"
                 + " properties are exposed as roles: new ones, computed from"
                 + " roles of the source (total), overriding existing ones"
                 + " (name), or holding a state not present in the source"
                 + " (selected)."
    hint: "click on framed roles to change the quantity in the source, or"
          + " the selection, stored only in the proxy. The selection follows"
          + " rows when they are moved."

    log: SignalLog {
        model: objectProxyModel
        title: "Signals of ObjectProxyModel"
        checkedRole: "total"
    }

    DemoListModel {
        id: products

        initialItems: [
            { name: "Bread", price: 5, quantity: 2 },
            { name: "Butter", price: 8, quantity: 1 },
            { name: "Cheese", price: 12, quantity: 3 }
        ]
        createItem: number => ({ name: `Product ${number}`, price: number, quantity: 1 })
    }

    //! [snippet]
    ObjectProxyModel {
        id: objectProxyModel

        sourceModel: products

        delegate: QtObject {
            readonly property string name: model.name.toUpperCase()
            readonly property real total: model.price * model.quantity
            property bool selected: false
        }

        expectedRoles: ["name", "price", "quantity"]
        exposedRoles: ["name", "total", "selected"]
    }

    function setSelected(row: int, selected: bool) {
        // objects created from the delegate are accessible by row
        objectProxyModel.proxyObject(row).selected = selected
    }
    //! [snippet]

    function selectAll(selected: bool) {
        for (let i = 0; i < objectProxyModel.rowCount(); i++)
            setSelected(i, selected)
    }

    SourcePanel {
        title: "ListModel"
        model: products
        roles: ["price", "quantity"]
        roleEditors: ({
            price: row => products.setProperty(
                row, "price", products.get(row).price + 1),
            quantity: row => products.setProperty(
                row, "quantity", products.get(row).quantity % 5 + 1)
        })
        colorRole: "price"
    }

    FlowArrow {}

    ModelPanel {
        title: "ObjectProxyModel"
        demonstrated: true
        model: objectProxyModel
        roles: ["price", "quantity", "total", "selected"]
        roleEditors: ({
            selected: row => root.setSelected(
                row, !objectProxyModel.proxyObject(row).selected)
        })
        colorRole: "price"

        DemoButton {
            text: "Select all"
            onClicked: root.selectAll(true)
        }

        DemoButton {
            text: "Unselect all"
            onClicked: root.selectAll(false)
        }
    }
}
