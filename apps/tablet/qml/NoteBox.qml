import QtQuick

// A warning, a caution, a check to tick or a hint. A warning has to catch the eye, so it is red and says so.
Rectangle {
    id: note
    property string kind: "info" // "warning", "caution", "check" or "info"
    property string text: ""
    property string limits: "" // Of a measurement
    property bool isDone: false
    property bool remind: false // Someone wanted to go on with this check still open.
    readonly property bool isCheck: kind === "check"
    readonly property bool isSerious: kind === "warning" || kind === "caution"
    readonly property color strong: kind === "warning" ? Theme.warningStrong : Theme.cautionStrong
    readonly property string kindName: kind === "warning" ? qsTr("Warning") : qsTr("Caution") // Of a serious one
    signal tapped() // Only for a check

    height: Math.max(lines.implicitHeight + 2 * Theme.gap, isCheck ? Theme.largeTouch : 0)
    radius: Theme.radius
    color: kind === "warning" ? Theme.warning : kind === "caution" ? Theme.caution : Theme.page
    border.width: isSerious ? 2 : isCheck && !isDone && remind ? 3 : 0
    border.color: isSerious ? strong : Theme.accent
    Accessible.role: isCheck ? Accessible.CheckBox : Accessible.StaticText
    Accessible.name: (isSerious ? kindName + ": " : "") + words.text
    Accessible.checked: isDone
    Accessible.onPressAction: if (isCheck) note.tapped()
    Accessible.onToggleAction: if (isCheck) note.tapped()

    Rectangle { // The strong color at the left
        visible: note.isSerious
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: 10
        color: note.strong
        topLeftRadius: note.radius
        bottomLeftRadius: note.radius
    }
    Rectangle {
        id: box
        visible: note.isCheck
        anchors { left: parent.left; verticalCenter: parent.verticalCenter; margins: Theme.gap }
        width: 32
        height: 32
        radius: 6
        color: note.isDone ? Theme.accent : Theme.panel
        border.color: note.isDone ? Theme.accent : Theme.quiet
        border.width: 2
        Text {
            anchors.centerIn: parent
            visible: note.isDone
            text: "\u2713"
            color: Theme.accentInk
            font.family: Theme.family
            font.pixelSize: Theme.px(22)
        }
    }
    TapHandler {
        enabled: note.isCheck
        onTapped: note.tapped()
    }
    Column {
        id: lines
        anchors { left: note.isCheck ? box.right : parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.gap; leftMargin: note.isSerious ? 10 + Theme.gap : Theme.gap }
        Text {
            objectName: "noteHeading"
            width: parent.width
            visible: note.isSerious
            wrapMode: Text.Wrap
            text: note.kindName
            color: note.strong
            font.family: Theme.family
            font.pixelSize: Theme.px(20)
            font.weight: Font.Bold
        }
        Text {
            id: words
            width: parent.width
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: (note.isCheck ? qsTr("Check: ") : "") + note.text + (note.limits ? "\n" + note.limits : "")
            color: note.isSerious ? Theme.noteInk : Theme.ink
            font.family: Theme.family
            font.pixelSize: Theme.px(18)
            font.weight: note.isSerious ? Font.DemiBold : Font.Normal
        }
    }
}
