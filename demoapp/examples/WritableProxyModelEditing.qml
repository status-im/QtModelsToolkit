import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "Rows can be edited, inserted and removed in the proxy, while"
                 + " the source remains untouched. The proxy knows what was"
                 + " changed, so it can be saved to the source or reverted."
    hint: "make some changes in the proxy, see the summary below the list, then"
          + " save or revert them. Edit also a row in the source: roles changed"
          + " in the proxy have priority."

    log: SignalLog {
        model: writableModel
        title: "Signals of WritableProxyModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: products

        initialItems: [
            { productId: 1, name: "Bread", price: 5 },
            { productId: 2, name: "Butter", price: 8 },
            { productId: 3, name: "Cheese", price: 12 },
            { productId: 4, name: "Milk", price: 4 }
        ]
        createItem: number => ({
            productId: number, name: `Product ${number}`, price: number
        })
    }

    //! [snippet]
    WritableProxyModel {
        id: writableModel

        sourceModel: products
    }

    function saveChanges() {
        const rowOf = item => ModelQuery.indexOf(products, "productId", item.productId)

        // changes are collected first, modifying the source affects the proxy
        const removed = writableModel.getRemovedItems()
        const edited = writableModel.getEditedItems()
        const inserted = writableModel.getInsertedItems()

        writableModel.revert()

        removed.forEach(item => products.remove(rowOf(item)))
        edited.forEach(item => products.set(rowOf(item), item))

        // an edited row removed from the source becomes an inserted one, it may
        // be back in the source meanwhile
        inserted.forEach(item => {
            if (rowOf(item) === -1)
                products.append(item)
            else
                products.set(rowOf(item), item)
        })
    }
    //! [snippet]

    property int nextId: 100
    property var changes: ({})

    function updateChanges() {
        const names = items => items.map(item => item.name).join(", ") || "-"

        changes = {
            "dirty": writableModel.dirty,
            "edited": names(writableModel.getEditedItems()),
            "inserted": names(writableModel.getInsertedItems()),
            "removed": names(writableModel.getRemovedItems())
        }
    }

    Component.onCompleted: updateChanges()

    Connections {
        target: writableModel

        function onDataChanged() { Qt.callLater(root.updateChanges) }
        function onRowsInserted() { Qt.callLater(root.updateChanges) }
        function onRowsRemoved() { Qt.callLater(root.updateChanges) }
        function onModelReset() { Qt.callLater(root.updateChanges) }
        function onDirtyChanged() {
            Qt.callLater(root.updateChanges)
            root.log.add("dirtyChanged", writableModel.dirty)
        }
    }

    SourcePanel {
        title: "ListModel"
        model: products
        roles: ["productId", "price"]
        roleEditors: ({
            price: row => products.setProperty(row, "price",
                                               products.get(row).price + 1)
        })
        colorRole: "productId"
    }

    FlowArrow {}

    ModelPanel {
        title: "WritableProxyModel"
        demonstrated: true
        model: writableModel
        roles: ["productId", "price"]
        roleEditors: ({
            price: row => writableModel.set(
                row, { price: writableModel.get(row).price + 1 })
        })
        colorRole: "productId"
        info: root.changes

        actions: [
            {
                icon: "add",
                toolTip: "Insert a row before",
                trigger: row => writableModel.insert(row, {
                    productId: root.nextId++, name: "New product", price: 1
                })
            },
            {
                icon: "edit",
                toolTip: "Edit",
                trigger: row => writableModel.set(
                    row, { name: `${writableModel.get(row).name}!` })
            },
            {
                icon: "remove",
                toolTip: "Remove",
                trigger: row => writableModel.remove(row)
            }
        ]

        DemoButton {
            text: "Append"
            onClicked: writableModel.append({
                productId: root.nextId++, name: "New product", price: 1
            })
        }

        DemoButton {
            text: "revert()"
            enabled: writableModel.dirty
            onClicked: writableModel.revert()
        }

        DemoButton {
            text: "Save to the source"
            highlighted: enabled
            enabled: writableModel.dirty
            onClicked: root.saveChanges()
        }
    }
}
