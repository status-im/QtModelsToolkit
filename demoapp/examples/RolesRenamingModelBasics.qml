import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    description: "Selected roles are exposed under different names, the rest"
                 + " remains untouched. It allows using a model with a component"
                 + " or another proxy expecting specific names of roles."
    hint: "compare names of roles in both models. Edit, drag, append or shuffle"
          + " rows, everything is forwarded, also names of the changed roles."

    log: SignalLog {
        model: renamingModel
        title: "Signals of RolesRenamingModel"
        checkedRole: "name"
    }

    DemoListModel {
        id: tokens

        initialItems: [
            { tokenId: "1", title: "Token 1", communityId: "1" },
            { tokenId: "2", title: "Token 2", communityId: "1" },
            { tokenId: "3", title: "Token 3", communityId: "2" },
            { tokenId: "4", title: "Token 4", communityId: "" }
        ]
        createItem: number => ({
            tokenId: String(number), title: `Token ${number}`, communityId: "3"
        })
        editItem: item => ({ title: `${item.title}*` })
    }

    //! [snippet]
    RolesRenamingModel {
        id: renamingModel

        sourceModel: tokens

        mapping: [
            RoleRename { from: "tokenId"; to: "id" },
            RoleRename { from: "title"; to: "name" }
        ]
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: tokens
        titleRole: "title"
        roles: ["tokenId", "title", "communityId"]
        colorRole: "tokenId"
    }

    FlowArrow {}

    ModelPanel {
        title: "RolesRenamingModel"
        demonstrated: true
        model: renamingModel
        roles: ["id", "name", "communityId"]
        colorRole: "id"
    }
}
