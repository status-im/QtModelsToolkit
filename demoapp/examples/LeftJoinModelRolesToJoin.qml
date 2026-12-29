import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "Names of joined roles must differ from roles of the left"
                 + " model. Here both models have the role \"name\", so it's"
                 + " renamed in the right one. The property rolesToJoin limits"
                 + " roles taken from the right model to the needed ones."
    hint: "edit a customer to see that the change is reflected in all its"
          + " orders. Roles not listed in rolesToJoin (email) are not exposed."

    log: SignalLog {
        model: joinModel
        title: "Signals of LeftJoinModel"
        checkedRole: "customerName"
    }

    DemoListModel {
        id: orders

        initialItems: [
            { name: "Keyboard", customerId: "c1" }, { name: "Mouse", customerId: "c2" },
            { name: "Monitor", customerId: "c1" }
        ]
        createItem: number => ({ name: `Order ${number}`, customerId: "c2" })
    }

    DemoListModel {
        id: customers

        initialItems: [
            { customerId: "c1", name: "Alice", city: "Gdynia", email: "alice@example.com" },
            { customerId: "c2", name: "Bob", city: "Lublin", email: "bob@example.com" }
        ]
        createItem: number => ({
            customerId: `c${number}`, name: `Customer ${number}`,
            city: "Warsaw", email: `customer${number}@example.com`
        })
    }

    //! [snippet]
    LeftJoinModel {
        id: joinModel

        leftModel: orders

        rightModel: RolesRenamingModel {
            sourceModel: customers

            mapping: RoleRename { from: "name"; to: "customerName" }
        }

        joinRole: "customerId"
        rolesToJoin: ["customerName", "city"]
    }
    //! [snippet]

    SourcePanel {
        title: "Orders (left)"
        model: orders
        roles: ["customerId"]
        roleEditors: ({
            customerId: row => orders.setProperty(
                row, "customerId", Theme.nextOf(["c1", "c2"],
                                                orders.get(row).customerId))
        })
        colorRole: "customerId"
    }

    SourcePanel {
        title: "Customers (right)"
        model: customers
        roles: ["customerId", "city", "email"]
        colorRole: "customerId"
    }

    FlowArrow {}

    ModelPanel {
        title: "LeftJoinModel"
        demonstrated: true
        model: joinModel
        roles: ["customerId", "customerName", "city", "email"]
        colorRole: "customerId"
    }
}
