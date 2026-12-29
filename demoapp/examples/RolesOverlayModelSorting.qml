import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    description: "Roles of the overlay can be used by other proxies like any"
                 + " other role, here to keep pinned rows at the top. Values can"
                 + " be saved and restored, e.g. between runs of the app."
    hint: "pin some rows and save them. Then unpin all, or reset the source,"
          + " and restore the saved entries."

    log: SignalLog {
        model: overlayModel
        title: "Signals of RolesOverlayModel"
        checkedRole: "pinned"
    }

    DemoListModel {
        id: notes

        initialItems: [
            { noteId: "1", name: "Shopping list" }, { noteId: "2", name: "Ideas" },
            { noteId: "3", name: "Passwords, not here" }, { noteId: "4", name: "Trip" },
            { noteId: "5", name: "Recipes" }
        ]
        createItem: number => ({ noteId: String(number), name: `Note ${number}` })
    }

    //! [snippet]
    RolesOverlayModel {
        id: overlayModel

        sourceModel: notes
        keyRole: "noteId"
        defaults: ({ pinned: false })
    }

    SortFilterProxyModel {
        id: sortedModel

        sourceModel: overlayModel

        sorters: [
            RoleSorter { roleName: "pinned"; sortOrder: Qt.DescendingOrder },
            StringSorter { roleName: "name" }
        ]
    }

    // [{ key: "2", pinned: true }, ...], null when nothing was saved
    property var savedEntries: null

    function save() {
        savedEntries = overlayModel.entries()
    }

    function restore() {
        overlayModel.setEntries(savedEntries)
    }
    //! [snippet]

    component PinPanel: ModelPanel {
        roles: ["pinned"]
        colorRole: "noteId"
        markerRole: "pinned"
        markerColor: value => value ? Theme.accent : "transparent"
    }

    SourcePanel {
        title: "ListModel"
        model: notes
        colorRole: "noteId"
    }

    FlowArrow {}

    PinPanel {
        title: "RolesOverlayModel"
        demonstrated: true
        model: overlayModel
        info: ({ "saved": root.savedEntries ? JSON.stringify(root.savedEntries)
                                          : "-" })
        actions: [
            {
                icon: "pin",
                toolTip: "Pin or unpin",
                trigger: row => {
                    const key = notes.get(row).noteId
                    overlayModel.set(key, "pinned", !overlayModel.get(key, "pinned"))
                }
            }
        ]

        DemoButton {
            text: "Unpin all"
            onClicked: overlayModel.clear()
        }

        DemoButton {
            text: "Save"
            onClicked: root.save()
        }

        DemoButton {
            text: "Restore"
            enabled: root.savedEntries !== null
            onClicked: root.restore()
        }
    }

    FlowArrow {}

    PinPanel {
        kind: "Helper proxy"
        title: "Sorted model"
        model: sortedModel
    }
}
