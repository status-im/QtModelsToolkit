import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "The source model can be modified and replaced also when there"
                 + " are unsaved changes in the proxy. Moves in the source are"
                 + " reflected, edited roles stay with their rows. Setting"
                 + " another source discards the changes."
    hint: "insert and remove rows at the given position in the proxy, edit some"
          + " and move rows of the source. Then swap the source."

    log: SignalLog {
        model: writableModel
        title: "Signals of WritableProxyModel"
        checkedRole: "name"
    }

    component NumberedModel: DemoListModel {
        createItem: number => ({ key: number, name: `Item ${number}` })
    }

    NumberedModel {
        id: bigModel

        initialItems: Array.from({ length: 1000 }, (_, i) => createItem(i + 1))
    }

    NumberedModel {
        id: smallModel

        initialItems: Array.from({ length: 5 }, (_, i) => createItem(i + 11))
    }

    //! [snippet]
    WritableProxyModel {
        id: writableModel

        sourceModel: bigModel
    }

    function swapSource() {
        writableModel.sourceModel = writableModel.sourceModel === bigModel
            ? smallModel : bigModel
    }
    //! [snippet]

    Connections {
        target: writableModel

        function onDirtyChanged() {
            root.log.add("dirtyChanged", writableModel.dirty)
        }
    }

    SourcePanel {
        title: model === bigModel ? "Big ListModel" : "Small ListModel"
        model: writableModel.sourceModel
        colorRole: "key"

        DemoButton {
            text: "Swap the source"
            onClicked: root.swapSource()
        }
    }

    FlowArrow {}

    ModelPanel {
        id: writablePanel

        // -1 when the text is not a valid position
        readonly property int position: positionField.acceptableInput
                                        ? parseInt(positionField.text) : -1

        title: "WritableProxyModel"
        demonstrated: true
        model: writableModel
        colorRole: "key"
        info: ({ "dirty": writableModel.dirty })

        actions: [
            {
                icon: "edit",
                toolTip: "Edit",
                trigger: row => writableModel.set(
                    row, { name: `${writableModel.get(row).name}!` })
            }
        ]

        DemoTextField {
            id: positionField

            width: 50
            text: "0"
            validator: IntValidator { bottom: 0 }
        }

        DemoButton {
            text: "Insert at"
            enabled: writablePanel.position >= 0
                     && writablePanel.position <= writablePanel.count
            onClicked: writableModel.insert(writablePanel.position, {
                key: writablePanel.count + 1, name: `Item ${writablePanel.count + 1}`
            })
        }

        DemoButton {
            text: "Remove at"
            enabled: writablePanel.position >= 0
                     && writablePanel.position < writablePanel.count
            onClicked: writableModel.remove(writablePanel.position)
        }

        DemoButton {
            text: "revert()"
            enabled: writableModel.dirty
            onClicked: writableModel.revert()
        }
    }
}
