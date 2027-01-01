import QtQuick

// All that the app shows when it cannot start. Needs no 3D.
Window {
    id: window
    property string text: ""
    width: 720
    height: 320
    visible: true
    title: qsTr("Spark Assembler Operator")
    color: Theme.page

    Text {
        anchors { fill: parent; margins: 40 }
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: window.text
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(20)
    }
}
