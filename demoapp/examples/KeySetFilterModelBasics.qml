import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "Only rows whose key is in the given set of keys are accepted."
                 + " Checking a row costs a single hash lookup, no expression is"
                 + " evaluated."
    hint: "click on rows of the source to add or remove their keys. Change a"
          + " key of the row by clicking on the framed role, invert the filter."

    log: SignalLog {
        model: filterModel
        title: "Signals of KeySetFilterModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: members

        initialItems: [
            { memberId: "m1", name: "Alice" }, { memberId: "m2", name: "Bob" },
            { memberId: "m3", name: "Carol" }, { memberId: "m4", name: "Dave" },
            { memberId: "m5", name: "Eve" }
        ]
        createItem: number => ({ memberId: `m${number}`, name: `Member ${number}` })
    }

    //! [snippet]
    KeySetFilterModel {
        id: filterModel

        sourceModel: members
        keyRoleName: "memberId"
        keys: ["m2", "m4"]
        invert: invertCheckBox.checked
    }

    function toggleKey(key: string) {
        filterModel.keys = filterModel.keys.includes(key)
            ? filterModel.keys.filter(k => k !== key)
            : [...filterModel.keys, key]
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: members
        roles: ["memberId"]
        roleEditors: ({
            memberId: row => members.setProperty(
                row, "memberId", members.get(row).memberId === "m2" ? "m9" : "m2")
        })
        colorRole: "name"
        clickable: true
        isHighlighted: row => row < members.count
                              && filterModel.keys.includes(members.get(row).memberId)

        onRowClicked: row => root.toggleKey(members.get(row).memberId)
    }

    FlowArrow {}

    ModelPanel {
        title: "KeySetFilterModel"
        demonstrated: true
        model: filterModel
        roles: ["memberId"]
        colorRole: "name"
        showInstances: true
        info: ({ "keys": [...filterModel.keys].sort().join(", ") })

        DemoButton {
            text: "Remove all keys"
            enabled: filterModel.keys.length > 0
            onClicked: filterModel.keys = []
        }

        DemoCheckBox {
            id: invertCheckBox

            text: "invert"
        }
    }
}
