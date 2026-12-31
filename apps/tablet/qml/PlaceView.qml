import QtQuick

// Asks where the operator works, when the work is divided between stations. Covers everything until then.
Rectangle {
    id: view
    property var places: [] // Each with station, place and name
    signal chosen(string station, string place)

    color: Theme.page
    MouseArea { // Nothing below gets a touch or the wheel.
        anchors.fill: parent
        onWheel: (wheel) => wheel.accepted = true
    }
    Text {
        id: question
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; margins: 40 }
        text: qsTr("Where do you work?")
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(28)
        font.weight: Font.DemiBold
    }
    ListView {
        objectName: "placeList"
        anchors { top: question.bottom; bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; margins: 2 * Theme.gap }
        width: Math.min(560, parent.width - 4 * Theme.gap)
        clip: true
        spacing: Theme.gap
        boundsBehavior: Flickable.StopAtBounds
        model: view.places
        delegate: StepButton {
            required property var modelData
            width: ListView.view.width
            text: modelData.name
            onClicked: view.chosen(modelData.station, modelData.place)
        }
    }
}
