import QtQuick
import QtQuick.Layouts

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "ConcatModel establishes its roles when the first row appears"
                 + " in any of the sources. An empty ListModel has no roles"
                 + " yet, so they have to be declared in expectedRoles if the"
                 + " model is filled later than the other ones."
    hint: "append a row to Contacts. The role \"phone\" is not available in"
          + " the model without expectedRoles because the other source, filled"
          + " earlier, doesn't have it."

    log: SignalLog {
        model: withExpectedRoles
        title: "Signals, with expectedRoles"
        checkedRole: "name"
    }

    DemoListModel {
        id: groups

        initialItems: [{ name: "Family" }, { name: "Work" }]
        createItem: number => ({ name: `Group ${number}` })
    }

    DemoListModel {
        id: contacts

        createItem: number => ({ name: `Contact ${number}`, phone: `555-010${number % 10}` })
    }

    //! [snippet]
    ConcatModel {
        id: withoutExpectedRoles

        sources: [
            SourceModel { model: groups },
            SourceModel { model: contacts }
        ]
    }

    ConcatModel {
        id: withExpectedRoles

        sources: [
            SourceModel { model: groups },
            SourceModel { model: contacts }
        ]

        expectedRoles: ["name", "phone"]
    }
    //! [snippet]

    ColumnLayout {
        Layout.preferredWidth: 1
        spacing: Theme.spacing

        SourcePanel {
            title: "Groups"
            model: groups
            colorRole: "name"
        }

        SourcePanel {
            title: "Contacts"
            model: contacts
            roles: ["phone"]
            colorRole: "name"
        }
    }

    FlowArrow {}

    ModelPanel {
        title: "No expectedRoles"
        demonstrated: true
        model: withoutExpectedRoles
        roles: ["phone"]
        colorRole: "name"
    }

    ModelPanel {
        title: "With expectedRoles"
        demonstrated: true
        model: withExpectedRoles
        roles: ["phone"]
        colorRole: "name"
    }
}
