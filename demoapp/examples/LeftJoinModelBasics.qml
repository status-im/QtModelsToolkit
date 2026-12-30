import QtQuick

import QtModelsToolkit
import QtModelsToolkitDemo

ExamplePage {
    id: root

    readonly property var colors: ["tomato", "seagreen", "royalblue", "orange", "orchid"]

    description: "All rows of the left model are extended with roles of the"
                 + " matching row from the right model, like in SQL LEFT JOIN."
                 + " Roles of rows with no match are undefined."
    hint: "click on framed roles: changed color of a community is reflected in"
          + " all its tokens, a changed communityId joins another community."
          + " Remove a community, or append the missing one."

    log: SignalLog {
        model: joinModel
        title: "Signals of LeftJoinModel"
        checkedRole: "community"
    }

    DemoListModel {
        id: tokens

        initialItems: [
            { name: "Token 1", communityId: "1" }, { name: "Token 2", communityId: "1" },
            { name: "Token 3", communityId: "2" }, { name: "Token 4", communityId: "4" },
            { name: "Token 5", communityId: "" }
        ]
        createItem: number => ({
            name: `Token ${number}`,
            communityId: String(1 + number % Math.max(1, communities.count))
        })
    }

    DemoListModel {
        id: communities

        initialItems: [
            { communityId: "1", community: "Cats", color: "tomato" },
            { communityId: "2", community: "Dogs", color: "seagreen" },
            { communityId: "3", community: "Birds", color: "royalblue" }
        ]
        createItem: number => ({
            communityId: String(number), community: `Community ${number}`,
            color: root.colors[number % root.colors.length]
        })
        editItem: item => ({ community: `${item.community}*` })
    }

    //! [snippet]
    LeftJoinModel {
        id: joinModel

        leftModel: tokens
        rightModel: communities

        joinRole: "communityId"
    }
    //! [snippet]

    SourcePanel {
        title: "Tokens (left)"
        model: tokens
        roles: ["communityId"]
        roleEditors: ({
            communityId: row => tokens.setProperty(
                row, "communityId", Theme.nextOf(["1", "2", "3", "4", ""],
                                                 tokens.get(row).communityId))
        })
        colorRole: "communityId"

        DemoButton {
            text: "Append 100"
            onClicked: tokens.insertItems(tokens.count, 100)
        }
    }

    SourcePanel {
        title: "Communities (right)"
        model: communities
        titleRole: "community"
        roles: ["communityId", "color"]
        roleEditors: ({
            color: row => communities.setProperty(
                row, "color", Theme.nextOf(root.colors, communities.get(row).color))
        })
        colorRole: "communityId"
        markerRole: "color"
        markerColor: value => value ?? "transparent"

        DemoButton {
            text: "Append 10"
            onClicked: communities.insertItems(communities.count, 10)
        }
    }

    FlowArrow {}

    ModelPanel {
        title: "LeftJoinModel"
        demonstrated: true
        model: joinModel
        roles: ["communityId", "community", "color"]
        colorRole: "communityId"
        markerRole: "color"
        markerColor: value => value ?? "transparent"
    }
}
