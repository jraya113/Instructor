import QtQuick

// One picture over the whole screen. A tap closes it.
Rectangle {
    id: view
    property var picture: null // With source and caption
    property real roomAbove: 0 // For what lies over it at the top

    visible: picture !== null
    color: "#e6101418"

    MouseArea {
        anchors.fill: parent
        onClicked: view.picture = null
        onWheel: (wheel) => wheel.accepted = true
    }
    Image {
        objectName: "largePicture"
        anchors { fill: parent; margins: 40; topMargin: Math.max(40, view.roomAbove); bottomMargin: 90 }
        source: view.picture ? view.picture.source : ""
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }
    Text {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 24 }
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: view.picture ? view.picture.caption : ""
        color: "#ffffff"
        font.family: Theme.family
        font.pixelSize: Theme.px(20)
    }
}
