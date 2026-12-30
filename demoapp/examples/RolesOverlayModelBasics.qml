import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "Writable roles with default values are added to the source"
                 + " model. Values are bound to the key of the row, and only"
                 + " those different from defaults are stored."
    hint: "click on framed roles in the proxy, then drag rows of the source:"
          + " values follow their keys. Remove a row and reset the source to"
          + " see that values are dropped along with the key. All values are dropped also"
          + " when defaults are changed."

    log: SignalLog {
        model: overlayModel
        title: "Signals of RolesOverlayModel"
        checkedRole: "priority"
    }

    DemoListModel {
        id: chats

        initialItems: [
            { chatId: "general", name: "General" }, { chatId: "random", name: "Random" },
            { chatId: "support", name: "Support" }, { chatId: "news", name: "News" }
        ]
        createItem: number => ({ chatId: `chat${number}`, name: `Chat ${number}` })
    }

    //! [snippet]
    RolesOverlayModel {
        id: overlayModel

        sourceModel: chats
        keyRole: "chatId"

        defaults: ({
            muted: false,
            priority: highPriorityCheckBox.checked ? 5 : 0
        })
    }

    function toggleMuted(chatId: string) {
        overlayModel.set(chatId, "muted", !overlayModel.get(chatId, "muted"))
    }

    function increasePriority(chatId: string) {
        overlayModel.set(chatId, "priority", overlayModel.get(chatId, "priority") + 1)
    }
    //! [snippet]

    // result of a method, has to be updated explicitly
    property string entries: "[]"

    function updateEntries() {
        entries = JSON.stringify(overlayModel.entries())
    }

    Connections {
        target: overlayModel

        function onDataChanged() { root.updateEntries() }
        function onRowsRemoved() { Qt.callLater(root.updateEntries) }
        function onModelReset() { root.updateEntries() }
    }

    SourcePanel {
        title: "ListModel"
        model: chats
        roles: ["chatId"]
        colorRole: "chatId"
    }

    FlowArrow {}

    ModelPanel {
        title: "RolesOverlayModel"
        demonstrated: true
        model: overlayModel
        roles: ["chatId", "muted", "priority"]
        roleEditors: ({
            muted: row => root.toggleMuted(chats.get(row).chatId),
            priority: row => root.increasePriority(chats.get(row).chatId)
        })
        colorRole: "chatId"
        info: ({ "entries()": root.entries })

        DemoButton {
            text: "clear()"
            toolTip: "Bring back default values"
            onClicked: overlayModel.clear()
        }

        DemoCheckBox {
            id: highPriorityCheckBox

            text: "Default priority: 5"
            toolTip: "Changing defaults drops all values"
        }
    }
}
