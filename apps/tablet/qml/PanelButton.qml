import QtQuick

// A button at the top that opens or closes a panel, or does something at once.
Rectangle {
    id: button
    property string text: ""
    property bool open: false
    property bool isLarge: false // Hits beside it count too, for gloves.
    signal clicked()

    implicitWidth: label.implicitWidth + 2 * 18
    implicitHeight: Theme.touch
    radius: Theme.radius
    color: open ? Theme.accent : Theme.panel
    border.color: open ? Theme.accent : Theme.line
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: button.clicked()

    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, button.width - 2 * 18)
        elide: Text.ElideRight
        text: button.text
        textFormat: Text.PlainText
        color: button.open ? "#ffffff" : Theme.ink
        font.pixelSize: 18
    }
    MouseArea {
        anchors.fill: parent
        anchors.margins: button.isLarge ? (Theme.touch - Theme.largeTouch) / 2 : 0
        onClicked: button.clicked()
    }
}
