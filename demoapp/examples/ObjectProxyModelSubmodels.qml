import QtQuick
import QtQuick.Layouts

import QtModelsToolkit
import QtModelsToolkitDemo
import SortFilterProxyModel

ExamplePage {
    id: root

    readonly property var colors: [
        "mediumpurple", "limegreen", "tomato", "royalblue", "orange"
    ]

    description: "Every token has a submodel with balances per network. The"
                 + " delegate is a model itself: it joins the submodel with"
                 + " networks, filters and sorts it, and calculates the sum,"
                 + " used then to sort tokens. The view gets a ready submodel."
    hint: "click on balances to increase them and see tokens changing their"
          + " position, change colors or names of networks, set the minimum"
          + " balance."

    log: SignalLog {
        model: sortedModel
        title: "Signals of the sorted model"
        checkedRole: "name"
    }

    function increaseBalance(tokenName: string, chainId: string) {
        const row = ModelQuery.indexOf(tokens, "name", tokenName)
        const balances = ModelQuery.get(tokens, row, "balances")
        const balanceRow = ModelQuery.indexOf(balances, "chainId", chainId)

        balances.setProperty(balanceRow, "balance",
                             balances.get(balanceRow).balance + 10)
    }

    DemoListModel {
        id: networks

        initialItems: ["Mainnet", "Optimism", "Status", "Arbitrum", "Sepolia"].map(
            (name, i) => ({ chainId: String(i + 1), name, color: root.colors[i] }))
    }

    DemoListModel {
        id: tokens

        // tokens with random balances in some of the networks
        initialItems: Array.from({ length: 300 }, (_, i) => {
            const balances = ["1", "2", "3", "4", "5"]
                .filter(() => Math.random() < 0.5)
                .map(chainId => ({
                    chainId, balance: 1 + Math.floor(Math.random() * 200)
                }))

            return {
                name: `Token ${i + 1}`,
                balances: balances.length ? balances : [{ chainId: "1", balance: 1 }]
            }
        })
    }

    //! [snippet]
    ObjectProxyModel {
        id: objectProxyModel

        sourceModel: tokens

        delegate: SortFilterProxyModel {
            id: delegateRoot

            // exposed as roles
            readonly property SortFilterProxyModel balances: this
            readonly property int balancesCount: model.balances.ModelCount.count
            readonly property real sum: aggregator.value

            sourceModel: LeftJoinModel {
                leftModel: model.balances
                rightModel: networks
                joinRole: "chainId"
            }

            filters: RangeFilter {
                roleName: "balance"
                minimumValue: thresholdSlider.value
            }

            sorters: RoleSorter {
                roleName: "name"
                enabled: sortCheckBox.checked
            }

            readonly property SumAggregator aggregator: SumAggregator {
                model: delegateRoot
                roleName: "balance"
            }
        }

        expectedRoles: ["balances"]
        exposedRoles: ["balances", "balancesCount", "sum"]
    }

    SortFilterProxyModel {
        id: sortedModel

        sourceModel: objectProxyModel

        sorters: RoleSorter {
            roleName: "sum"
            ascendingOrder: false
        }
    }
    //! [snippet]

    ModelPanel {
        Layout.preferredWidth: 0.8

        kind: "Source model"
        title: "Networks"
        model: networks
        roles: ["chainId", "color"]
        roleEditors: ({
            color: row => networks.setProperty(
                row, "color", Theme.nextOf(root.colors, networks.get(row).color))
        })
        actions: [
            { icon: "edit", toolTip: "Edit", trigger: row => networks.edit(row) }
        ]
        markerRole: "color"
        markerColor: value => value ?? "transparent"
    }

    ModelPanel {
        kind: "Source model"
        title: "Tokens"
        model: tokens
        colorRole: "name"

        rowContent: SubmodelTags {
            model: rowModel?.balances ?? null
            textOf: item => `${item.chainId}: ${item.balance}`
            clickable: true
            onClicked: item => root.increaseBalance(rowModel.name, item.chainId)
        }
    }

    FlowArrow {}

    ModelPanel {
        Layout.preferredWidth: 1.4

        title: "ObjectProxyModel, sorted by sum"
        demonstrated: true
        model: sortedModel
        roles: ["sum", "balancesCount"]
        colorRole: "name"

        rowContent: SubmodelTags {
            model: rowModel?.balances ?? null
            textOf: item => `${item.name}: ${item.balance}`
            frameColorOf: item => item.color
            clickable: true
            onClicked: item => root.increaseBalance(rowModel.name, item.chainId)
        }

        DemoSlider {
            id: thresholdSlider

            width: Math.min(210, parent.width)

            text: "Min. balance"
            to: 201
        }

        DemoCheckBox {
            id: sortCheckBox

            text: "Sort networks by name"
        }
    }
}
