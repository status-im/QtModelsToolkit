import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    // numbers of the members belonging to channels
    readonly property var channels: ({
        "Team A": number => number <= 10,
        "Team B": number => number >= 6 && number <= 14,
        "Even numbers": number => number % 2 === 0,
        "Divisible by 3": number => number % 3 === 0
    })

    description: "A typical use is switching a list between channels of the same"
                 + " community. Assigning keys replaces the whole set and the"
                 + " model is filtered in a single pass."
    hint: "switch between teams, the difference is small and only the changed"
          + " rows are notified, so delegates of common rows are kept (see"
          + " numbers with #). Then switch between big channels, there is"
          + " a single reset instead of hundreds of notifications."

    log: SignalLog {
        model: filterModel
        title: "Signals of KeySetFilterModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: members

        initialItems: Array.from({ length: 500 }, (_, i) => ({
            memberId: String(i + 1), name: `Member ${i + 1}`
        }))
    }

    //! [snippet]
    KeySetFilterModel {
        id: filterModel

        sourceModel: members
        keyRoleName: "memberId"
        keys: channelKeys(channelComboBox.currentText)

        function channelKeys(channel: string): list<string> {
            const belongs = root.channels[channel]
            const keys = []

            for (let i = 1; belongs && i <= 500; i++) {
                if (belongs(i))
                    keys.push(String(i))
            }

            return keys
        }
    }
    //! [snippet]

    ModelPanel {
        kind: "Source model"
        title: "ListModel"
        model: members
        colorRole: "memberId"
    }

    FlowArrow {}

    ModelPanel {
        title: "KeySetFilterModel"
        demonstrated: true
        model: filterModel
        colorRole: "memberId"
        showInstances: true
        info: ({ "keys": `${filterModel.keys.length} members of the channel` })

        DemoComboBox {
            id: channelComboBox

            width: 160
            model: Object.keys(root.channels)
        }
    }
}
