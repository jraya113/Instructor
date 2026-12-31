import QtQuick

// All steps with the current one highlighted, so that the operator sees how far the work is.
Rectangle {
    id: panel
    property var titles: []
    property var phaseStarts: [] // For each step, the name of the phase that begins with it, or nothing
    property int step: 0 // Counted from 1
    property var doneSteps: [] // Counted from 1
    signal stepTapped(int step)

    radius: Theme.radius
    color: Theme.panel
    border.color: Theme.line

    MouseArea { // Keeps touches and the wheel away from the model below.
        anchors.fill: parent
        onWheel: (wheel) => wheel.accepted = true
    }
    Text {
        id: heading
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
        text: qsTr("Step %1 of %2").arg(panel.step).arg(panel.titles.length)
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(20)
        font.weight: Font.DemiBold
    }
    Rectangle { // How far the work is
        id: track
        anchors { left: parent.left; right: parent.right; top: heading.bottom; margins: Theme.gap }
        height: 6
        radius: 3
        color: Theme.line
        Rectangle {
            width: panel.titles.length > 0 ? parent.width * panel.doneSteps.length / panel.titles.length : 0
            height: parent.height
            radius: 3
            color: Theme.accent
        }
    }
    ListView {
        id: list
        objectName: "stepList"
        anchors { left: parent.left; right: parent.right; top: track.bottom; bottom: parent.bottom; margins: Theme.gap }
        clip: true
        spacing: 4
        boundsBehavior: Flickable.StopAtBounds
        model: panel.titles
        currentIndex: panel.step - 1
        highlightMoveDuration: 200
        highlightRangeMode: ListView.ApplyRange // Keeps the current step in view, with some around it
        preferredHighlightBegin: height * 0.25
        preferredHighlightEnd: height * 0.75
        delegate: Column {
            id: entry
            required property int index
            required property string modelData
            readonly property string phase: panel.phaseStarts[index] ?? ""
            readonly property bool isCurrent: index === panel.step - 1
            readonly property bool isDone: panel.doneSteps.includes(index + 1)
            width: list.width
            Text {
                objectName: "phase" + entry.index
                width: parent.width
                visible: entry.phase !== ""
                topPadding: entry.index > 0 ? Theme.gap : 0
                bottomPadding: 4
                leftPadding: 8
                text: entry.phase
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                color: Theme.emphasis
                font.family: Theme.family
                font.pixelSize: Theme.px(17)
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Rectangle {
                width: parent.width
                height: Math.max(Theme.touch, label.implicitHeight + Theme.gap)
                radius: 8
                color: entry.isCurrent ? Theme.accent : "transparent"
                Text {
                    id: mark
                    anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                    width: Theme.px(30)
                    horizontalAlignment: Text.AlignHCenter
                    text: entry.isDone && !entry.isCurrent ? "\u2713" : entry.index + 1
                    color: entry.isCurrent ? Theme.accentInk : entry.isDone ? Theme.emphasis : Theme.quiet
                    font.family: Theme.family
                    font.pixelSize: Theme.px(18)
                    font.weight: Font.DemiBold
                }
                Text {
                    id: label
                    anchors { left: mark.right; right: parent.right; margins: 8; verticalCenter: parent.verticalCenter }
                    text: entry.modelData
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    color: entry.isCurrent ? Theme.accentInk : entry.isDone ? Theme.quiet : Theme.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(17)
                }
                TapHandler { onTapped: panel.stepTapped(entry.index + 1) }
            }
        }
    }
}
