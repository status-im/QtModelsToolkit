import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "ModelEntry finds a row by a value of the key role and exposes"
                 + " it as an object with bindable properties. It follows the"
                 + " row when it's moved, and all changes of its data."
    hint: "click on a row to select it, then drag it, edit or click on a"
          + " framed role to change its value. Remove the row, or change its"
          + " id, and reset the source to see how availability changes."

    log: SignalLog {
        title: "Signals of ModelEntry"
    }

    DemoListModel {
        id: users

        initialItems: [
            { userId: "u1", name: "Alice", status: "online" },
            { userId: "u2", name: "Bob", status: "away" },
            { userId: "u3", name: "Carol", status: "offline" },
            { userId: "u4", name: "Dave", status: "online" }
        ]
        createItem: number => ({
            userId: `u${number}`, name: `User ${number}`, status: "online"
        })
    }

    //! [snippet]
    ModelEntry {
        id: entry

        sourceModel: users
        key: "userId"
        value: "u2"

        onItemChanged: root.log.add("itemChanged")
        onRowChanged: root.log.add("rowChanged", row)
        onRolesChanged: root.log.add("rolesChanged", roles)
        onAvailableChanged: root.log.add("availableChanged", available)
    }

    component UserLabel: Label {
        // properties of the item can be used in bindings
        text: entry.available ? `${entry.item.name} is ${entry.item.status}`
                              : "No such user"
    }
    //! [snippet]

    // notifications about changes of particular roles
    Connections {
        target: entry.available ? entry.item : null

        function onUserIdChanged() { root.log.add("item.userIdChanged", entry.item.userId) }
        function onNameChanged() { root.log.add("item.nameChanged", entry.item.name) }
        function onStatusChanged() { root.log.add("item.statusChanged", entry.item.status) }
    }

    SourcePanel {
        title: "ListModel"
        model: users
        roles: ["userId", "status"]
        roleEditors: ({
            userId: row => users.setProperty(
                row, "userId", users.get(row).userId === "u2" ? "u9" : "u2"),
            status: row => users.setProperty(
                row, "status", Theme.nextOf(["online", "away", "offline"],
                                            users.get(row).status))
        })
        colorRole: "userId"
        clickable: true
        isHighlighted: row => row === entry.row

        onRowClicked: row => entry.value = users.get(row).userId
    }

    FlowArrow {}

    InfoPanel {
        title: "ModelEntry"
        demonstrated: true

        info: ({
            "key": entry.key,
            "value": entry.value,
            "available": entry.available,
            "row": entry.row,
            "roles": entry.roles.join(", ")
        })

        content: [
            ItemCard {
                title: "item"
                item: entry.item
                roles: entry.roles
                colorRole: "userId"
            },

            UserLabel {
                font.pixelSize: 17
            }
        ]

        DemoButton {
            text: "Select u2"
            onClicked: entry.value = "u2"
        }

        DemoButton {
            text: "Select an unknown id"
            onClicked: entry.value = "unknown"
        }
    }
}
