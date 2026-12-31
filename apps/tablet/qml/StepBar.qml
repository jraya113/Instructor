import QtQuick

// The bar at the bottom: which step is shown, and the way to the next one.
Rectangle {
    id: bar
    property string title: ""
    property string phase: "" // The group of steps that this one is in. Can be empty
    property int step: 0 // Counted from 1. 0 when there are no steps
    property int count: 0
    signal previous()
    signal next()
    signal finished() // On the last step

    height: Math.max(previousButton.implicitHeight, words.implicitHeight) + 2 * Theme.gap
    radius: Theme.radius
    color: Theme.panel
    border.color: Theme.line

    DragHandler { // A swipe goes to the next step or back.
        target: null
        yAxis.enabled: false
        onActiveChanged: {
            if (!active && Math.abs(activeTranslation.x) > 60) {
                if (activeTranslation.x < 0 && bar.step < bar.count) {
                    bar.next()
                } else if (activeTranslation.x > 0 && previousButton.enabled) {
                    bar.previous()
                }
            }
        }
    }

    StepButton {
        id: previousButton
        objectName: "previousButton"
        anchors { left: parent.left; leftMargin: Theme.gap; verticalCenter: parent.verticalCenter }
        text: qsTr("Previous")
        enabled: bar.step > 1
        onClicked: bar.previous()
    }
    Column {
        id: words
        anchors {
            left: previousButton.right; right: nextButton.left; margins: Theme.gap
            verticalCenter: parent.verticalCenter
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: bar.count > 0 ? bar.title : qsTr("No steps yet")
            color: Theme.ink
            font.family: Theme.family
            font.pixelSize: Theme.px(22)
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: bar.count > 0
            objectName: "stepNumber"
            elide: Text.ElideMiddle // The number stays readable behind a long name.
            textFormat: Text.PlainText
            text: (bar.phase ? bar.phase + "  \u00b7  " : "") + qsTr("Step %1 of %2").arg(bar.step).arg(bar.count)
            color: Theme.quiet
            font.family: Theme.family
            font.pixelSize: Theme.px(16)
        }
    }
    StepButton {
        id: nextButton
        objectName: "nextButton"
        anchors { right: parent.right; rightMargin: Theme.gap; verticalCenter: parent.verticalCenter }
        text: bar.count > 0 && bar.step === bar.count ? qsTr("Finish unit") : qsTr("Next")
        enabled: bar.count > 0
        onClicked: bar.step < bar.count ? bar.next() : bar.finished()
    }
}
