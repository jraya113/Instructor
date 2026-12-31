import QtQuick

// A few words over the bottom of the model, about what went wrong or what became of something.
Rectangle {
    property alias text: words.text
    width: Math.min(560 * Theme.widthScale, parent.width - 2 * Theme.gap)
    height: words.implicitHeight + 2 * Theme.gap
    radius: Theme.radius
    color: Theme.caution
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text
    Text {
        id: words
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: Theme.noteInk
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
    }
}
