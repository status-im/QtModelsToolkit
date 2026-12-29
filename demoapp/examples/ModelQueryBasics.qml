import QtQuick
import QtQuick.Layouts

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    property int selectedRow: 0

    description: "ModelQuery is a singleton with functions for inspecting any"
                 + " model from JavaScript code: names of roles, values of"
                 + " a given row, searching. They are one-time calls, not"
                 + " updated when the model changes."
    hint: "select a row, change the role and the searched value. Compare"
          + " searching for \"alice\" with and without case sensitivity."

    log: SignalLog {
        title: "Calls of ModelQuery"
    }

    DemoListModel {
        id: contacts

        initialItems: [
            { name: "Alice", city: "Gdynia", age: 31 },
            { name: "Bob", city: "Lublin", age: 45 },
            { name: "Carol", city: "Gdynia", age: 27 }
        ]
        createItem: number => ({ name: `Contact ${number}`, city: "Warsaw", age: 20 })
    }

    //! [snippet]
    property var results: ({})

    function runQueries() {
        const role = roleComboBox.currentText
        const value = valueField.text
        const mode = caseCheckBox.checked ? Qt.CaseSensitive : Qt.CaseInsensitive

        results = {
            "isModel(contacts)": ModelQuery.isModel(contacts),
            "roleNames(contacts)": ModelQuery.roleNames(contacts).join(", "),
            [`roleByName(contacts, "${role}")`]: ModelQuery.roleByName(contacts, role),
            [`get(contacts, ${selectedRow})`]:
                JSON.stringify(ModelQuery.get(contacts, selectedRow)),
            [`get(contacts, ${selectedRow}, "${role}")`]:
                ModelQuery.get(contacts, selectedRow, role),
            [`indexOf(contacts, "${role}", "${value}")`]:
                ModelQuery.indexOf(contacts, role, value),
            [`contains(contacts, "${role}", "${value}", mode)`]:
                ModelQuery.contains(contacts, role, value, mode)
        }
    }
    //! [snippet]

    function runAndLog() {
        runQueries()
        log.add("indexOf", ModelQuery.indexOf(contacts, roleComboBox.currentText,
                                              valueField.text))
    }

    Component.onCompleted: runQueries()

    // queries are repeated after every change of the model
    Connections {
        target: contacts

        function onDataChanged() { Qt.callLater(root.runQueries) }
        function onRowsInserted() { Qt.callLater(root.runQueries) }
        function onRowsRemoved() { Qt.callLater(root.runQueries) }
        function onRowsMoved() { Qt.callLater(root.runQueries) }
    }

    SourcePanel {
        Layout.preferredWidth: 0.8

        title: "ListModel"
        model: contacts
        roles: ["city", "age"]
        roleEditors: ({
            age: row => contacts.setProperty(row, "age", contacts.get(row).age + 1)
        })
        colorRole: "name"
        clickable: true
        isHighlighted: row => row === root.selectedRow

        onRowClicked: row => {
            root.selectedRow = row
            root.runQueries()
        }
    }

    FlowArrow {}

    InfoPanel {
        title: "ModelQuery"
        demonstrated: true
        info: root.results

        DemoComboBox {
            id: roleComboBox

            width: 90
            model: ["name", "city", "age"]

            onActivated: root.runAndLog()
        }

        DemoTextField {
            id: valueField

            width: 110
            placeholderText: "Value"
            text: "alice"

            onTextEdited: root.runAndLog()
        }

        DemoCheckBox {
            id: caseCheckBox

            text: "Case sensitive"
            onToggled: root.runQueries()
        }
    }
}
