import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    description: "A flat model with thousands of collectibles is filtered by"
                 + " value and then grouped by the collection. Changes of the"
                 + " filter are reflected in the submodels, groups with no rows"
                 + " left disappear."
    hint: "move the slider and see how groups shrink and disappear, and what is"
          + " notified by the top-level model."

    log: SignalLog {
        model: groupingModel
        title: "Signals of GroupingModel"
        checkedRole: "collection"
    }

    DemoListModel {
        id: collectibles

        function generate() {
            const random = max => Math.floor(Math.random() * max)
            const items = []

            for (let i = 1; i <= 1000; i++) {
                for (let j = 1 + random(10); j > 0; j--)
                    items.push({
                        name: `Token ${i}/${j}`,
                        collection: `Collection ${i}`,
                        value: random(200)
                    })
            }

            initialItems = items
        }

        Component.onCompleted: generate()
    }

    //! [snippet]
    SortFilterProxyModel {
        id: filteredModel

        sourceModel: collectibles

        filters: RangeFilter {
            roleName: "value"
            minimumValue: thresholdSlider.value
        }
    }

    GroupingModel {
        id: groupingModel

        sourceModel: filteredModel
        groupingRoleName: "collection"
        submodelRoleName: "collectibles"
    }
    //! [snippet]

    ModelPanel {
        kind: "Source model"
        title: "ListModel"
        model: collectibles
        roles: ["collection", "value"]
        colorRole: "collection"

        DemoButton {
            text: "Generate again"
            onClicked: collectibles.generate()
        }
    }

    FlowArrow {}

    ModelPanel {
        kind: "Helper proxy"
        title: "Filtered model"
        model: filteredModel
        roles: ["collection", "value"]
        colorRole: "collection"

        DemoSlider {
            id: thresholdSlider

            width: Math.min(210, parent.width)

            text: "Min. value"
            to: 200
            value: 100
        }
    }

    FlowArrow {}

    ModelPanel {
        title: "GroupingModel"
        demonstrated: true
        model: groupingModel
        titleRole: "collection"
        colorRole: "collection"

        rowContent: SubmodelTags {
            model: rowModel?.collectibles ?? null
            textOf: item => item.value
        }
    }
}
