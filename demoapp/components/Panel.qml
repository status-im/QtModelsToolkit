import QtQuick
import QtQuick.Layouts

// Frame with a header at the top and controls at the bottom. Base of all panels
// placed in ExamplePage.
Rectangle {
    id: root

    // role of the presented object in the example, displayed above the title
    property string kind
    property string title
    property string details

    // the object demonstrated in the example
    property bool demonstrated: false

    readonly property int padding: 10

    // fills the space between the header and the controls
    property alias body: bodyItem.data

    // controls placed at the bottom
    default property alias controls: controlsFlow.data

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 1

    radius: 8
    color: Theme.surface
    border.color: demonstrated ? Theme.accent : Theme.border
    border.width: demonstrated ? 2 : 1

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: Theme.spacing

        PanelHeader {
            kind: root.kind
            title: root.title
            details: root.details
            demonstrated: root.demonstrated
        }

        Item {
            id: bodyItem

            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        Flow {
            id: controlsFlow

            Layout.fillWidth: true

            visible: children.length > 0
            spacing: 6
        }
    }
}
