import QtQuick

// A field to type into, with a hint while it is empty.
Rectangle {
    id: field
    property alias text: input.text
    property alias inputMethodHints: input.inputMethodHints
    property string hint: ""
    signal edited(string typed) // By the person, not by the program

    implicitWidth: 240
    implicitHeight: Math.max(Theme.touch, input.implicitHeight + Theme.gap)
    radius: Theme.radius
    color: Theme.field
    border.color: input.activeFocus ? Theme.accent : Theme.line
    border.width: input.activeFocus ? 2 : 1

    TextInput {
        id: input
        anchors { fill: parent; leftMargin: Theme.gap; rightMargin: Theme.gap }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        selectByMouse: true
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
        onTextEdited: field.edited(text)
        Accessible.role: Accessible.EditableText
        Accessible.name: field.hint
    }
    Text {
        anchors { fill: parent; leftMargin: Theme.gap; rightMargin: Theme.gap }
        verticalAlignment: Text.AlignVCenter
        visible: input.text.length === 0
        elide: Text.ElideRight
        text: field.hint
        textFormat: Text.PlainText
        color: Theme.quiet
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
    }
}
