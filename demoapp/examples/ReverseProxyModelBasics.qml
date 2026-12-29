import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "Rows of the source are exposed in the reverse order. No"
                 + " sorting is involved, so it's a cheap way to present e.g."
                 + " the newest messages, appended at the end, at the top of the"
                 + " list."
    hint: "append, drag and edit rows of the source. Every change is translated"
          + " to a single corresponding change of the proxy."

    log: SignalLog {
        model: reverseModel
        title: "Signals of ReverseProxyModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: messages

        initialItems: [
            { name: "Hello!" }, { name: "How are you?" }, { name: "Fine, thanks" },
            { name: "See you soon" }
        ]
        createItem: number => ({ name: `Message ${number}` })
    }

    //! [snippet]
    ReverseProxyModel {
        id: reverseModel

        sourceModel: messages
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: messages
        colorRole: "name"
    }

    FlowArrow {}

    ModelPanel {
        title: "ReverseProxyModel"
        demonstrated: true
        model: reverseModel
        colorRole: "name"
        showInstances: true
    }
}
