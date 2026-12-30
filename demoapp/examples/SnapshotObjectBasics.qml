import QtQuick
import QtQuick.Controls.Basic

import QtModelsToolkit
import QtModelsToolkitDemo
import QtModelsToolkitDemo.Snapshots

ExamplePage {
    id: root

    description: "SnapshotObject keeps a static copy of all properties of an"
                 + " object, as a map. Models and other objects held by the"
                 + " properties are copied as well. Snapshots are taken from"
                 + " C++, here a simple subclass exposes that to QML."
    hint: "modify the object by clicking on framed properties, compare with the"
          + " snapshot and take it again. ModelEntry uses it internally to cache"
          + " removed items."

    log: SignalLog {
        title: "Signals of SnapshotObject"
    }

    DemoListModel {
        id: tagsModel

        initialItems: [{ name: "work" }, { name: "urgent" }]
        createItem: number => ({ name: `tag ${number}` })
    }

    //! [snippet]
    QtObject {
        id: note

        property string title: "Meeting"
        property int priority: 1
        property var tags: tagsModel
    }

    // class DemoSnapshotObject : public qtmt::SnapshotObject
    // void DemoSnapshotObject::grab(QObject* object)
    // {
    //     grabSnapshot(object);
    // }
    DemoSnapshotObject {
        id: snapshotObject

        onSnapshotChanged: root.log.add("snapshotChanged")
        onAvailableChanged: root.log.add("availableChanged", available)

        Component.onCompleted: grab(note)
    }
    //! [snippet]

    component PropertyCard: Rectangle {
        id: card

        property var object
        property bool editable: false

        width: parent.width
        height: column.height + 20
        radius: Theme.radius
        color: Theme.control

        Column {
            id: column

            x: 10
            y: 10
            width: parent.width - 20
            spacing: 8

            RoleTag {
                role: "title"
                value: card.object?.title
                editable: card.editable
                onClicked: note.title += "*"
            }

            RoleTag {
                role: "priority"
                value: card.object?.priority
                editable: card.editable
                onClicked: note.priority++
            }

            Label {
                text: "tags:"
                color: Theme.mutedText
            }

            SubmodelTags {
                width: parent.width
                model: card.object?.tags ?? null
                frameColorOf: item => Theme.border
            }
        }
    }

    InfoPanel {
        kind: "Source object"
        title: "QtObject"

        content: PropertyCard {
            object: note
            editable: true
        }

        DemoButton {
            text: "Add a tag"
            onClicked: tagsModel.insertItems(tagsModel.count)
        }

        DemoButton {
            text: "Remove a tag"
            enabled: tagsModel.count > 0
            onClicked: tagsModel.removeItems(tagsModel.count - 1)
        }
    }

    FlowArrow {}

    InfoPanel {
        kind: "Copy"
        title: "SnapshotObject"
        demonstrated: true
        info: ({ "available": snapshotObject.available })

        content: PropertyCard {
            visible: snapshotObject.available
            object: snapshotObject.snapshot
        }

        DemoButton {
            text: "Take a snapshot"
            highlighted: true
            onClicked: snapshotObject.grab(note)
        }

        DemoButton {
            text: "Clear"
            enabled: snapshotObject.available
            onClicked: snapshotObject.grab(null)
        }
    }
}
