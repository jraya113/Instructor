import QtQuick

// What to do in this step, with its warnings first.
Panel {
    id: panel
    property string text: ""
    property var notes: []
    title: qsTr("Instruction")

    Repeater {
        model: panel.notes
        Rectangle {
            id: note
            required property var modelData
            readonly property bool isSerious: modelData.kind === "warning" || modelData.kind === "caution"
            width: parent.width
            height: words.implicitHeight + 2 * Theme.gap
            radius: Theme.radius
            color: modelData.kind === "warning" ? Theme.warning : modelData.kind === "caution" ? Theme.caution : Theme.page

            Text {
                id: words
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: ({ warning: qsTr("Warning: "), caution: qsTr("Caution: "), check: qsTr("Check: ") }[note.modelData.kind] || "") + note.modelData.text
                color: Theme.ink
                font.pixelSize: 18
                font.weight: note.isSerious ? Font.DemiBold : Font.Normal
            }
        }
    }
    Text {
        width: parent.width
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: panel.text ? panel.text : qsTr("This step has no text.")
        color: panel.text ? Theme.ink : Theme.quiet
        font.pixelSize: 18
    }
}
