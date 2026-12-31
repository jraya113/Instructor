import QtQuick

// What operators have written to the author about this step, and what the author answered.
Column {
    id: list
    property var notes: [] // As in FeedbackBox
    readonly property var kinds: ({
        order: qsTr("Out of sequence"), tool: qsTr("Wrong tool"), fastener: qsTr("Wrong fastener"), part: qsTr("Wrong part"),
        unclear: qsTr("Not clear"), wrong: qsTr("Something is wrong"), idea: qsTr("Idea")
    })
    spacing: Theme.gap
    visible: notes.length > 0

    function stateOf(note) {
        const answer = note.answer !== "" ? "\n" + note.answer : ""
        if (note.waits) {
            return qsTr("Not sent yet")
        }
        return (note.state === "done" ? qsTr("Changed by the author") : note.state === "declined" ? qsTr("The author leaves it as it is")
                                                                                                 : qsTr("Sent to the author")) + answer
    }

    Text {
        width: parent.width
        text: qsTr("Notes to the author")
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
        font.weight: Font.DemiBold
    }
    Repeater {
        model: list.notes
        Rectangle {
            id: entry
            required property var modelData
            required property int index
            objectName: "operatorNote" + index
            width: parent.width
            height: lines.implicitHeight + 2 * Theme.gap
            radius: Theme.radius
            color: Theme.page
            Column {
                id: lines
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
                spacing: 4
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: [list.kinds[entry.modelData.kind] + (entry.modelData.about ? ": " + entry.modelData.about : ""), entry.modelData.text]
                          .filter(line => line).join("\n")
                    color: Theme.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(18)
                }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: [entry.modelData.day, entry.modelData.name].filter(part => part).join(", ") + "\n" + list.stateOf(entry.modelData)
                    color: Theme.quiet
                    font.family: Theme.family
                    font.pixelSize: Theme.px(16)
                }
            }
        }
    }
}
