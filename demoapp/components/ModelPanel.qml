import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Presents content of a model and controls related to that model.
Panel {
    id: root

    property alias model: listView.model
    readonly property alias count: listView.count

    // names and values displayed below the list, e.g. properties of the model
    property var info: null

    // roles presented in rows
    property string titleRole: "name"
    property list<string> roles: []

    // functions changing value of the given role, called with a row
    property var roleEditors: ({})

    // rows of the same value of the role have the same color in all panels
    property string colorRole

    // role and function used to mark rows with a color
    property string markerRole
    property var markerColor: value => "transparent"

    // additional content of a row, has access to "row" and "rowModel"
    property Component rowContent

    // buttons placed in rows: { icon, toolTip, trigger: row => {} }
    property var actions: []

    property bool clickable: false
    property var isHighlighted: row => false

    // shows if delegates are kept or created again
    property bool showInstances: false

    // allows dragging rows
    property bool movable: false

    property alias section: listView.section
    property string placeholderText: "No rows"

    signal rowClicked(int row)
    signal moveRequested(int from, int to)

    property int instancesCount: 0

    function nextInstance(): int {
        return ++instancesCount
    }

    // y is a position in the list view
    function dragRow(from: int, y: real) {
        const contentY = Math.max(0, Math.min(y, listView.height - 1))
                       + listView.contentY
        const to = listView.indexAt(listView.width / 2, contentY)

        if (to === -1 || to === from)
            return

        // rows may differ in height, passing the middle prevents from moving
        // them back and forth
        const item = listView.itemAtIndex(to)
        const middle = item.y + item.height / 2

        if (to > from ? contentY > middle : contentY < middle)
            root.moveRequested(from, to)
    }

    kind: "Proxy"
    details: count === 1 ? "1 row" : `${count} rows`

    body: ColumnLayout {
        id: bodyLayout

        anchors.fill: parent
        spacing: Theme.spacing

        ListView {
            id: listView

            Layout.fillWidth: true
            Layout.fillHeight: true

            clip: true
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds

            // no delegates outside the visible area, created asynchronously
            cacheBuffer: 0

            // placed in the margin of the panel, not over buttons of the rows
            ScrollBar.vertical: ScrollBar {
                parent: bodyLayout.parent
                x: bodyLayout.width + root.padding - width - 1
                y: listView.y
                height: listView.height
            }

            delegate: ModelRow {
                panel: root
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 20

                visible: listView.count === 0
                text: root.placeholderText
                color: Theme.mutedText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }

            add: Transition {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 250 }
            }
            remove: Transition {
                NumberAnimation { property: "opacity"; to: 0; duration: 200 }
            }

            // opacity is restored because the transition may interrupt adding
            move: Transition {
                NumberAnimation { property: "y"; duration: 200 }
                NumberAnimation { property: "opacity"; to: 1; duration: 200 }
            }
            displaced: Transition {
                NumberAnimation { property: "y"; duration: 200 }
                NumberAnimation { property: "opacity"; to: 1; duration: 200 }
            }
        }

        InfoBox {
            Layout.fillWidth: true

            visible: !!root.info
            entries: root.info ?? {}
        }
    }
}
