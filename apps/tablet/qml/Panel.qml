import QtQuick

// A light panel that floats over the model. Its content scrolls when it is too long.
Rectangle {
    id: panel
    property string title: ""
    default property alias content: column.data

    radius: Theme.radius
    color: Theme.panel
    border.color: Theme.line
    height: Math.min(heading.height + column.implicitHeight + 3 * Theme.gap, maximumHeight)
    property real maximumHeight: 400

    MouseArea { anchors.fill: parent } // Keeps touches away from the model below.
    Text {
        id: heading
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
        text: panel.title
        color: Theme.ink
        font.pixelSize: 20
        font.weight: Font.DemiBold
    }
    Flickable {
        anchors { left: parent.left; right: parent.right; top: heading.bottom; bottom: parent.bottom; margins: Theme.gap }
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: column
            width: parent.width
            spacing: Theme.gap
        }
    }
}
