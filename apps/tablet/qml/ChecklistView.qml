import QtQuick

// A checklist over the whole screen, because the work waits for it.
Rectangle {
    id: view
    property ChecklistRunner runner: null
    property bool remind: false
    signal otherFileWanted()

    function showOpenQuestion() {
        const first = runner.answers.findIndex(answer => answer.unfinished)
        if (first >= 0) {
            list.positionViewAtIndex(first, ListView.Contain)
        }
    }

    color: Theme.page
    MouseArea { // Nothing below gets a touch or the wheel.
        anchors.fill: parent
        onWheel: (wheel) => wheel.accepted = true
    }

    Connections {
        target: view.runner
        function onOpened() {
            view.remind = false
            who.text = view.runner.operatorName
            handover.text = ""
        }
    }

    Item {
        id: page
        anchors { top: parent.top; bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; margins: Theme.gap }
        width: Math.min(960, parent.width - 2 * Theme.gap)

        Text {
            id: title
            anchors { left: parent.left; right: corner.left; rightMargin: Theme.gap; verticalCenter: corner.verticalCenter }
            elide: Text.ElideRight
            text: view.runner ? view.runner.title : ""
            textFormat: Text.PlainText
            color: Theme.ink
            font.family: Theme.family
            font.pixelSize: Theme.px(28)
            font.weight: Font.DemiBold
        }
        PanelButton {
            id: corner
            objectName: "leaveButton"
            readonly property bool closes: !!view.runner && view.runner.canClose
            anchors { right: parent.right; top: parent.top }
            text: closes ? qsTr("Back to the steps") : qsTr("Open another file")
            onClicked: closes ? view.runner.close() : view.otherFileWanted()
        }
        ListView {
            id: list
            objectName: "questionList"
            anchors { left: parent.left; right: parent.right; top: corner.bottom; bottom: foot.top; topMargin: Theme.gap; bottomMargin: Theme.gap }
            clip: true
            spacing: 8
            cacheBuffer: 4000 // Keeps the fields that someone typed into
            boundsBehavior: Flickable.StopAtBounds
            model: view.runner ? view.runner.questions : []
            onHeightChanged: { // The message below takes some of the height, after the question was in view.
                if (view.runner && view.runner.problem !== "") {
                    view.showOpenQuestion()
                }
            }
            header: Column {
                width: ListView.view.width
                onHeightChanged: Qt.callLater(list.positionViewAtBeginning) // A list would grow upwards, out of view.
                spacing: Theme.gap
                MessageBox { // The unit before this one is finished, and its record is there.
                    objectName: "unitResultHere"
                    width: parent.width
                    visible: text !== ""
                    text: view.runner ? view.runner.result : ""
                    color: Theme.good
                }
                Rectangle {
                    readonly property bool hasNote: !!view.runner && view.runner.handover !== ""
                    width: parent.width
                    visible: hasNote
                    height: hasNote ? last.implicitHeight + 2 * Theme.gap : 0
                    radius: Theme.radius
                    color: Theme.caution
                    Text {
                        id: last
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: qsTr("From the last shift: %1").arg(view.runner ? view.runner.handover : "")
                        color: Theme.noteInk
                        font.family: Theme.family
                        font.pixelSize: Theme.px(18)
                    }
                }
            }
            delegate: Column {
                id: entry
                required property var modelData
                required property int index
                readonly property bool startsGroup: modelData.heading !== "" && (index === 0 || view.runner.questions[index - 1].heading !== modelData.heading)
                width: ListView.view.width
                spacing: 8
                Text {
                    visible: entry.startsGroup
                    topPadding: Theme.gap
                    text: entry.modelData.heading
                    textFormat: Text.PlainText
                    color: Theme.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(20)
                    font.weight: Font.DemiBold
                }
                ChecklistQuestion {
                    objectName: "question" + entry.index
                    width: parent.width
                    question: entry.modelData
                    answer: view.runner.answers[entry.index] || ({})
                    remind: view.remind
                    onValueGiven: (value) => view.runner.setValue(entry.index, value)
                    onNoteGiven: (note) => view.runner.setNote(entry.index, note)
                    onOtherGage: (gage) => view.runner.useGage(entry.index, gage)
                    onReleased: (lead, reason) => view.runner.release(entry.index, lead, reason)
                }
            }
        }
        Rectangle { // Shows that more questions follow, also when the list ends exactly between two.
            readonly property var area: list.visibleArea
            visible: area.heightRatio < 1
            x: list.width + 4
            y: list.y + area.yPosition * list.height
            width: 5
            height: area.heightRatio * list.height
            radius: width / 2
            color: Theme.quiet
        }
        Column {
            id: foot
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            spacing: Theme.gap
            InputField {
                id: handover
                objectName: "handoverField"
                visible: !!view.runner && view.runner.endsShift
                width: parent.width
                hint: qsTr("Note for the next shift")
            }
            Text {
                width: parent.width
                visible: text.length > 0
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: view.runner ? view.runner.problem : ""
                color: Theme.ink
                font.family: Theme.family
                font.pixelSize: Theme.px(18)
                font.weight: Font.DemiBold
            }
            Item {
                width: parent.width
                height: Math.max(Theme.largeTouch, who.implicitHeight, finish.implicitHeight)
                Text {
                    anchors { left: parent.left; right: who.left; rightMargin: Theme.gap; verticalCenter: parent.verticalCenter }
                    readonly property int unanswered: view.runner ? view.runner.left : 0
                    elide: Text.ElideRight
                    text: unanswered > 0 ? qsTr("%1 of %2 done").arg(list.count - unanswered).arg(list.count) : qsTr("All done")
                    color: Theme.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(20)
                }
                InputField {
                    id: who
                    objectName: "nameField"
                    anchors { right: finish.left; rightMargin: Theme.gap; verticalCenter: parent.verticalCenter }
                    hint: qsTr("Your name")
                }
                StepButton {
                    id: finish
                    objectName: "finishButton"
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: qsTr("Finish")
                    onClicked: {
                        if (!view.runner.finish(who.text, handover.text)) {
                            view.remind = true
                            view.showOpenQuestion()
                        }
                    }
                }
            }
        }
    }
}
