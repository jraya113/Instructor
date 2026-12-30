import QtQuick

Window {
    width: 1280
    height: 800
    minimumWidth: 640
    minimumHeight: 480
    visible: true
    title: qsTr("Instructor")
    color: Theme.page

    Text {
        anchors.centerIn: parent
        text: qsTr("Open a work instruction to begin.")
        color: Theme.quiet
        font.pixelSize: 22
    }

    StepBar {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.gap }
    }
}
