import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import QtModelsToolkitDemo.Snapshots

ExamplePage {
    id: root

    description: "SnapshotModel is a static, deep copy of another model,"
                 + " including its submodels. Snapshots are taken from C++, by"
                 + " calling grabSnapshot(). In this example a simple subclass"
                 + " exposes that method to QML."
    hint: "modify the source, also members of teams by clicking on them, or"
          + " remove all rows. The snapshot changes only when it's taken again."

    log: SignalLog {
        model: snapshotModel
        title: "Signals of SnapshotModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: teams

        initialItems: [
            { name: "Red", members: [{ name: "Alice" }, { name: "Bob" }] },
            { name: "Green", members: [{ name: "Carol" }] },
            { name: "Blue", members: [{ name: "Dave" }, { name: "Eve" }] }
        ]
        createItem: number => ({
            name: `Team ${number}`, members: [{ name: `Member ${number}` }]
        })
    }

    //! [snippet]
    // class DemoSnapshotModel : public qtmt::SnapshotModel
    // void DemoSnapshotModel::grab(QAbstractItemModel* model)
    // {
    //     grabSnapshot(*model);
    // }
    DemoSnapshotModel {
        id: snapshotModel

        Component.onCompleted: grab(teams)
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: teams
        colorRole: "name"

        rowContent: SubmodelTags {
            model: rowModel?.members ?? null
            clickable: true
            onClicked: item => item.name += "*"
        }

        DemoButton {
            text: "Clear"
            onClicked: teams.clear()
        }
    }

    FlowArrow {}

    ModelPanel {
        kind: "Copy"
        title: "SnapshotModel"
        demonstrated: true
        model: snapshotModel
        colorRole: "name"

        rowContent: SubmodelTags {
            model: rowModel?.members ?? null
        }

        DemoButton {
            text: "Take a snapshot"
            highlighted: true
            onClicked: snapshotModel.grab(teams)
        }
    }
}
