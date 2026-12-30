import QtQuick
import QtQuick.Shapes

// Simple line icon, drawn on a 16x16 grid.
Item {
    id: root

    property string name
    property color color: Theme.text

    readonly property var paths: ({
        "add": "M 8 3 V 13 M 3 8 H 13",
        "arrow": "M 2 8 H 13 M 9 4 L 13 8 L 9 12",
        "check": "M 3.5 8.5 L 6.5 11.5 L 12.5 4.5",
        "chevron": "M 6 4 L 10 8 L 6 12",
        "drag": "M 3 5 H 13 M 3 8 H 13 M 3 11 H 13",
        "edit": "M 3 13 L 3.6 10.2 L 11 2.8 L 13.2 5 L 5.8 12.4 Z M 9.5 4.3 L 11.7 6.5",
        "moon": "M 12.8 9.6 A 5.5 5.5 0 1 1 6.4 3.2 A 4.4 4.4 0 0 0 12.8 9.6 Z",
        "pin": "M 5 2.5 H 11 M 6 2.5 V 7 L 4 9.5 H 12 L 10 7 V 2.5 M 8 9.5 V 14",
        "plus": "M 8 5 V 11 M 5 8 H 11",
        "remove": "M 4.5 4.5 L 11.5 11.5 M 11.5 4.5 L 4.5 11.5",
        "sun": "M 8 5 A 3 3 0 1 1 7.99 5 Z M 8 1.5 V 2.7 M 8 13.3 V 14.5"
               + " M 1.5 8 H 2.7 M 13.3 8 H 14.5 M 3.4 3.4 L 4.2 4.2"
               + " M 11.8 11.8 L 12.6 12.6 M 12.6 3.4 L 11.8 4.2"
               + " M 4.2 11.8 L 3.4 12.6"
    })

    implicitWidth: 16
    implicitHeight: 16

    // Shape sets its implicit size to the size of the path
    Shape {
        anchors.fill: parent

        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: root.color
            strokeWidth: 1.4
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathSvg { path: root.paths[root.name] ?? "" }
        }
    }
}
