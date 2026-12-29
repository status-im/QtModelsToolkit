import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "With cacheOnRemoval the last known data of the row remain"
                 + " available after its removal from the source, e.g. to be"
                 + " displayed in a dialog that is still open. Two entries"
                 + " point at the same row, only one of them caches it."
    hint: "remove the highlighted row and compare both entries, then reset the"
          + " source to bring the row back."

    log: SignalLog {
        title: "Signals of the caching entry"
    }

    DemoListModel {
        id: files

        initialItems: [
            { path: "/a.txt", name: "a.txt", size: 12 },
            { path: "/b.txt", name: "b.txt", size: 48 },
            { path: "/c.txt", name: "c.txt", size: 7 }
        ]
        createItem: number => ({
            path: `/${number}.txt`, name: `${number}.txt`, size: number
        })
    }

    //! [snippet]
    ModelEntry {
        id: plainEntry

        sourceModel: files
        key: "path"
        value: "/b.txt"
    }

    ModelEntry {
        id: cachingEntry

        sourceModel: files
        key: "path"
        value: "/b.txt"
        cacheOnRemoval: cacheCheckBox.checked

        onAvailableChanged: root.log.add("availableChanged", available)
        onItemRemovedFromModelChanged:
            root.log.add("itemRemovedFromModelChanged", itemRemovedFromModel)
    }
    //! [snippet]

    component EntryPanel: InfoPanel {
        required property ModelEntry entry

        demonstrated: true

        info: ({
            "available": entry.available,
            "row": entry.row,
            "itemRemovedFromModel": entry.itemRemovedFromModel
        })

        content: ItemCard {
            title: "item"
            item: entry.item
            roles: entry.roles
            colorRole: "path"
        }
    }

    SourcePanel {
        title: "ListModel"
        model: files
        roles: ["size"]
        roleEditors: ({
            size: row => files.setProperty(row, "size", files.get(row).size + 1)
        })
        colorRole: "path"
        isHighlighted: row => row === plainEntry.row
    }

    FlowArrow {}

    EntryPanel {
        title: "Without cache"
        entry: plainEntry
    }

    EntryPanel {
        title: "With cache"
        entry: cachingEntry

        DemoCheckBox {
            id: cacheCheckBox

            text: "cacheOnRemoval"
            checked: true
        }
    }
}
