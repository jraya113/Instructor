import QtQuick

// All that the operator needs for this step at once: warnings, what to do, tools and screws, pictures.
Panel {
    id: panel
    property string text: ""
    property string notShown: "" // Which parts the model does not show
    property var notes: []
    property var tools: []
    property var fixtures: [] // The names of those that the work begins with
    property var fasteners: []
    property var pictures: []
    property var clips: []
    property string playingClip: ""
    property string clipProblem: ""
    property var doneChecks: [] // The places of the ticked checks in the notes
    property bool remind: false // Someone wanted to go on with checks still open
    signal pictureTapped(var picture)
    signal clipTapped(var clip)
    signal checkTapped(int note)
    property var waitsFor: [] // Steps of other people that have to be finished first
    signal finishedConfirmed()
    property var operatorNotes: [] // To the author
    title: qsTr("Instruction")

    Text {
        width: parent.width
        visible: panel.remind
        wrapMode: Text.Wrap
        text: panel.waitsFor.length > 0 ? qsTr("This step has to wait for others.") : qsTr("Tick the checks before you go on.")
        color: Theme.emphasis
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
        font.weight: Font.DemiBold
    }

    Rectangle {
        objectName: "notShown"
        width: parent.width
        visible: panel.notShown !== ""
        height: missing.implicitHeight + 2 * Theme.gap
        radius: Theme.radius
        color: Theme.caution
        Text {
            id: missing
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: panel.notShown
            color: Theme.noteInk
            font.family: Theme.family
            font.pixelSize: Theme.px(18)
            font.weight: Font.DemiBold
        }
    }

    Rectangle {
        width: parent.width
        visible: panel.waitsFor.length > 0
        height: waiting.implicitHeight + 2 * Theme.gap
        radius: Theme.radius
        color: Theme.caution
        border.width: panel.remind ? 3 : 0
        border.color: Theme.accent
        Column {
            id: waiting
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
            spacing: Theme.gap
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: qsTr("Wait until this is finished:") + "\n" + panel.waitsFor.join("\n")
                color: Theme.noteInk
                font.family: Theme.family
                font.pixelSize: Theme.px(18)
                font.weight: Font.DemiBold
            }
            StepButton {
                objectName: "finishedButton"
                width: parent.width
                text: qsTr("It is finished")
                onClicked: panel.finishedConfirmed()
            }
        }
    }

    Repeater {
        model: panel.notes
        Rectangle {
            id: note
            required property var modelData
            required property int index
            readonly property bool isCheck: modelData.kind === "check"
            readonly property bool isDone: isCheck && panel.doneChecks.indexOf(index) >= 0
            readonly property bool isSerious: modelData.kind === "warning" || modelData.kind === "caution"
            width: parent.width
            height: Math.max(words.implicitHeight + 2 * Theme.gap, isCheck ? Theme.largeTouch : 0)
            radius: Theme.radius
            border.width: isCheck && !isDone && panel.remind ? 3 : 0
            border.color: Theme.accent
            Accessible.role: isCheck ? Accessible.CheckBox : Accessible.StaticText
            Accessible.name: words.text
            Accessible.checked: isDone
            Accessible.onPressAction: if (isCheck) panel.checkTapped(index)
            Accessible.onToggleAction: if (isCheck) panel.checkTapped(index)
            color: modelData.kind === "warning" ? Theme.warning : modelData.kind === "caution" ? Theme.caution : Theme.page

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
                onTapped: panel.checkTapped(note.index)
            }
            Text {
                id: words
                anchors { left: note.isCheck ? box.right : parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.gap }
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: ({ warning: qsTr("Warning: "), caution: qsTr("Caution: "), check: qsTr("Check: ") }[note.modelData.kind] || "") + note.modelData.text
                      + (note.modelData.limits ? "\n" + note.modelData.limits : "")
                color: note.isSerious ? Theme.noteInk : Theme.ink
                font.family: Theme.family
                font.pixelSize: Theme.px(18)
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
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
    }
    ToolList {
        width: parent.width
        tools: panel.tools
        fixtures: panel.fixtures
        fasteners: panel.fasteners
        onPictureTapped: (picture) => panel.pictureTapped(picture)
    }
    Repeater {
        model: panel.pictures
        Column {
            id: entry
            required property var modelData
            width: parent.width
            spacing: 4
            Image {
                width: parent.width
                source: entry.modelData.source
                sourceSize.width: 800
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                Accessible.role: Accessible.Button
                Accessible.name: entry.modelData.caption ? entry.modelData.caption : qsTr("Picture")
                TapHandler { onTapped: panel.pictureTapped(entry.modelData) }
            }
            Text {
                width: parent.width
                visible: text.length > 0
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: entry.modelData.caption
                color: Theme.quiet
                font.family: Theme.family
                font.pixelSize: Theme.px(16)
            }
        }
    }
    Repeater {
        model: panel.clips
        PanelButton {
            required property var modelData
            readonly property string name: modelData.caption ? modelData.caption : modelData.isVideo ? qsTr("Video") : qsTr("Sound")
            width: parent.width
            open: panel.playingClip === modelData.name
            text: (open ? qsTr("Stop: %1") : modelData.isVideo ? qsTr("Watch: %1") : qsTr("Listen: %1")).arg(name)
            onClicked: panel.clipTapped(modelData)
        }
    }
    Text {
        width: parent.width
        visible: text.length > 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: panel.clipProblem
        color: Theme.quiet
        font.family: Theme.family
        font.pixelSize: Theme.px(16)
    }
    OperatorNotes {
        width: parent.width
        notes: panel.operatorNotes
    }
}
