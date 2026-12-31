import QtQuick

// One line of a checklist: the question, its answer, and what to do when it is not OK.
Rectangle {
    id: line
    property var question: ({}) // With text, kind, unit, limits and stop
    property var answer: ({})   // With value, note, gage, verdict, why and unfinished
    property bool remind: false // Someone wanted to finish while this was still open
    signal valueGiven(string value)
    signal noteGiven(string note)
    signal otherGage(string gage)
    signal released(string lead, string reason)

    readonly property bool takesOk: question.kind === "ok" || question.kind === "gage"
    readonly property bool isBad: answer.verdict === "bad"
    readonly property bool isColored: isBad || answer.verdict === "released" || answer.verdict === "good"
    readonly property color ink: isColored ? Theme.noteInk : Theme.ink
    property string asking: "" // "gage" or "lead", while its fields are open

    height: rows.implicitHeight + 2 * Theme.gap
    radius: Theme.radius
    color: isBad ? Theme.warning : answer.verdict === "released" ? Theme.caution : answer.verdict === "good" ? Theme.good : Theme.panel
    border.color: remind && answer.unfinished ? Theme.accent : Theme.line
    border.width: remind && answer.unfinished ? 3 : 1
    onAnswerChanged: { // Another gage takes the number back.
        if (value.text !== (answer.value || "")) {
            value.text = answer.value || ""
        }
    }
    onIsBadChanged: if (!isBad) asking = ""

    Column {
        id: rows
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap

        Item {
            width: parent.width
            height: Math.max(words.implicitHeight, controls.height)
            Column {
                id: words
                anchors { left: parent.left; right: controls.left; rightMargin: Theme.gap; verticalCenter: parent.verticalCenter }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: (line.question.kind === "gage" && line.answer.gage ? line.answer.gage + ": " : "") + (line.question.text || "")
                    color: line.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(20)
                }
                Text {
                    width: parent.width
                    visible: text.length > 0
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: [line.question.limits, line.question.kind === "measure" && line.answer.gage ? qsTr("Measure with %1").arg(line.answer.gage) : "", line.answer.why]
                          .filter(part => part).join("\n")
                    color: line.isColored ? Theme.noteInk : Theme.quiet
                    font.family: Theme.family
                    font.pixelSize: Theme.px(16)
                }
            }
            Row {
                id: controls
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: Theme.gap
                PanelButton {
                    objectName: "okButton"
                    visible: line.takesOk
                    height: Theme.largeTouch
                    text: qsTr("OK")
                    open: line.answer.value === "ok"
                    onClicked: line.valueGiven("ok")
                }
                PanelButton {
                    objectName: "notOkButton"
                    visible: line.takesOk
                    height: Theme.largeTouch
                    text: qsTr("Not OK")
                    open: line.answer.value === "not ok"
                    onClicked: line.valueGiven("not ok")
                }
                InputField {
                    id: value
                    objectName: "valueField"
                    visible: !line.takesOk
                    width: line.question.kind === "measure" ? 140 : 240
                    height: Theme.largeTouch
                    inputMethodHints: line.question.kind === "measure" ? Qt.ImhFormattedNumbersOnly : Qt.ImhNone
                    hint: line.question.kind === "measure" ? qsTr("Number") : qsTr("Type here")
                    onEdited: (typed) => line.valueGiven(typed)
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: text.length > 0
                    text: line.question.unit || ""
                    textFormat: Text.PlainText
                    color: line.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(20)
                }
            }
        }
        InputField {
            objectName: "noteField"
            visible: line.isBad && !line.question.stop
            width: parent.width
            hint: qsTr("What is wrong?")
            Component.onCompleted: text = line.answer.note || ""
            onEdited: (typed) => line.noteGiven(typed)
        }
        Row {
            visible: line.isBad && line.asking === ""
            spacing: Theme.gap
            PanelButton {
                visible: !!line.answer.gage
                text: qsTr("Use another gage")
                onClicked: line.asking = "gage"
            }
            PanelButton {
                objectName: "leadButton"
                visible: !!line.question.stop
                text: qsTr("Lead releases it")
                onClicked: line.asking = "lead"
            }
        }
        Flow {
            width: parent.width
            visible: line.isBad && line.asking !== ""
            spacing: Theme.gap
            InputField {
                id: gage
                visible: line.asking === "gage"
                hint: qsTr("ID on the gage")
            }
            InputField {
                id: lead
                objectName: "leadField"
                visible: line.asking === "lead"
                hint: qsTr("Name of the lead")
            }
            InputField {
                id: reason
                objectName: "reasonField"
                visible: line.asking === "lead"
                width: Math.min(360, line.width - 2 * Theme.gap)
                hint: qsTr("Reason")
            }
            PanelButton {
                objectName: "confirmButton"
                text: line.asking === "gage" ? qsTr("Use it") : qsTr("Release")
                onClicked: {
                    if (line.asking === "gage") {
                        line.otherGage(gage.text)
                        line.asking = ""
                    } else {
                        line.released(lead.text, reason.text)
                    }
                }
            }
            PanelButton {
                text: qsTr("Cancel")
                onClicked: line.asking = ""
            }
        }
    }
}
