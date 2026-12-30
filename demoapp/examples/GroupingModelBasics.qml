import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    description: "Consecutive rows with the same value of the grouping role are"
                 + " replaced by a single row with an additional role holding"
                 + " a submodel. Remaining roles have values from the first row"
                 + " of the group."
    hint: "drag \"Release\" up to split the group, or click on a project to"
          + " change it. Sort the source to have always one group per project."
          + " Moves reset the proxy, but edits, insertions and removals are"
          + " notified precisely."

    log: SignalLog {
        model: groupingModel
        title: "Signals of GroupingModel"
        checkedRole: "project"
    }

    DemoListModel {
        id: tasks

        initialItems: [
            { name: "Design", project: "App" }, { name: "Tests", project: "App" },
            { name: "Release", project: "App" }, { name: "Layout", project: "Web" },
            { name: "Texts", project: "Web" }, { name: "Paper", project: "Office" }
        ]
        createItem: number => ({ name: `Task ${number}`, project: "Office" })
    }

    //! [snippet]
    SortFilterProxyModel {
        id: sortedModel

        sourceModel: tasks
        sorters: RoleSorter { roleName: "project" }
    }

    GroupingModel {
        id: groupingModel

        sourceModel: sortCheckBox.checked ? sortedModel : tasks
        groupingRoleName: "project"
        submodelRoleName: "tasks"
    }
    //! [snippet]

    SourcePanel {
        title: "ListModel"
        model: tasks
        roles: ["project"]
        roleEditors: ({
            project: row => tasks.setProperty(
                row, "project", Theme.nextOf(["App", "Web", "Office"],
                                             tasks.get(row).project))
        })
        colorRole: "project"
    }

    FlowArrow {}

    ModelPanel {
        title: "GroupingModel"
        demonstrated: true
        model: groupingModel
        titleRole: "project"
        colorRole: "project"
        showInstances: true

        rowContent: SubmodelTags {
            model: rowModel?.tasks ?? null
        }

        DemoCheckBox {
            id: sortCheckBox

            text: "Sort the source by project"
        }
    }
}
