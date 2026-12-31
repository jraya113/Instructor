import QtMultimedia
import QtQuick

// One video over the whole screen. A tap closes it.
Rectangle {
    id: view
    required property Player player
    required property var clip // With name and caption
    property real roomAbove: 0 // For what lies over it at the top
    signal closed

    color: "#101418"
    Component.onCompleted: view.player.playClip(view.clip.name, screen)
    Component.onDestruction: view.player.stopClip()

    MouseArea {
        anchors.fill: parent
        onClicked: view.closed()
        onWheel: (wheel) => wheel.accepted = true
    }
    VideoOutput {
        id: screen
        anchors { fill: parent; margins: 40; topMargin: Math.max(40, view.roomAbove); bottomMargin: 90 }
    }
    Text {
        objectName: "videoText"
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 24 }
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: view.player.clipProblem ? view.player.clipProblem : view.clip ? view.clip.caption : ""
        color: "#ffffff"
        font.family: Theme.family
        font.pixelSize: Theme.px(20)
    }
}
