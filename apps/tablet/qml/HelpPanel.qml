import QtQuick

// What the operator can say. A tap closes it.
Panel {
    id: help
    property var examples: []
    signal closed()

    title: qsTr("What you can say")
    Text {
        width: parent.width
        text: help.examples.join("\n")
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        lineHeight: 1.4
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
    }
    PanelButton {
        text: qsTr("Close")
        onClicked: help.closed()
    }
}
