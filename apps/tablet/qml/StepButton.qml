import QtQuick

// A large button of the step bar.
Rectangle {
    id: button
    property string text: ""
    signal clicked()

    implicitWidth: Math.max(140, label.implicitWidth + 48)
    implicitHeight: Math.max(Theme.largeTouch, label.implicitHeight + 2 * Theme.gap)
    radius: Theme.radius
    opacity: enabled ? 1.0 : 0.35
    color: area.pressed ? Theme.accentPressed : Theme.accent
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: if (button.enabled) button.clicked()

    Text {
        id: label
        anchors.centerIn: parent
        text: button.text
        textFormat: Text.PlainText
        color: Theme.accentInk
        font.family: Theme.family
        font.pixelSize: Theme.px(20)
        font.weight: Font.DemiBold
    }
    MouseArea {
        id: area
        anchors.fill: parent
        onClicked: button.clicked()
    }
}
