import QtQuick

// Writes a note to the author, over the whole screen: a picture of the screen to draw on, and what is the matter.
Rectangle {
    id: view
    property FeedbackBox box: null
    property string kind: ""
    property var about: [] // The chosen things
    readonly property bool isWide: width > 900
    signal shopFolderWanted()
    signal marked(double x, double y) // As in MarkedPicture

    // The operator marked this part in the model, so the note is about it.
    function choose(thing) {
        box.addThing(thing)
        if (about.indexOf(thing) < 0) {
            about = about.concat([thing])
        }
    }
    function toggle(thing) {
        about = about.indexOf(thing) < 0 ? about.concat([thing]) : about.filter(each => each !== thing)
    }

    color: Theme.page
    MouseArea { // Nothing below gets a touch or the wheel.
        anchors.fill: parent
        onWheel: (wheel) => wheel.accepted = true
    }
    Connections {
        target: view.box
        function onOpenChanged() {
            view.kind = ""
            view.about = []
            words.text = ""
            who.text = view.box.operatorName
            page.contentY = 0
        }
    }

    component Heading: Text {
        width: parent ? parent.width : 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(20)
        font.weight: Font.DemiBold
    }
    component Choice: PanelButton { // Large enough for gloves
        implicitHeight: Math.max(Theme.largeTouch, Theme.px(18) + 2 * Theme.gap)
        width: Math.min(implicitWidth, parent.width)
    }

    Item {
        id: left
        anchors { left: parent.left; top: parent.top; margins: Theme.gap }
        width: view.isWide ? view.width - page.width - 3 * Theme.gap : view.width - 2 * Theme.gap
        height: view.isWide ? foot.y - 2 * Theme.gap : view.height * 0.4

        Heading {
            id: hint
            anchors { left: parent.left; right: undoButton.left; rightMargin: Theme.gap; verticalCenter: undoButton.verticalCenter }
            width: undefined
            text: qsTr("Circle it with your finger, or tap on it.")
        }
        PanelButton {
            id: undoButton
            objectName: "undoMarkButton"
            anchors { right: parent.right; top: parent.top }
            opacity: enabled ? 1 : 0.35
            enabled: marks.marks > 0
            text: qsTr("Take back")
            onClicked: marks.undo()
        }
        MarkedPicture {
            id: marks
            objectName: "markedPicture"
            anchors { left: parent.left; right: parent.right; top: undoButton.bottom; bottom: parent.bottom; topMargin: Theme.gap }
            picture: view.box.screen
            onMarked: (x, y) => view.marked(x, y)
            Accessible.role: Accessible.Graphic
            Accessible.name: hint.text
        }
    }

    Flickable {
        id: page
        anchors {
            right: parent.right; bottom: foot.top; margins: Theme.gap
            top: view.isWide ? parent.top : left.bottom
        }
        width: view.isWide ? Math.min(440 * Theme.widthScale, view.width * 0.45) : view.width - 2 * Theme.gap
        contentHeight: rows.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: rows
            width: parent.width
            spacing: Theme.gap
            Heading { text: qsTr("What is the matter?") }
            Flow {
                width: parent.width
                spacing: Theme.gap
                Repeater {
                    model: [
                        { kind: "order", text: qsTr("Out of sequence") },
                        { kind: "tool", text: qsTr("Wrong tool") },
                        { kind: "fastener", text: qsTr("Wrong fastener") },
                        { kind: "part", text: qsTr("Wrong part") },
                        { kind: "unclear", text: qsTr("Not clear") },
                        { kind: "wrong", text: qsTr("Something else is wrong") },
                        { kind: "idea", text: qsTr("Idea") }
                    ]
                    Choice {
                        required property var modelData
                        objectName: "kind-" + modelData.kind
                        text: modelData.text
                        open: view.kind === modelData.kind
                        onClicked: view.kind = modelData.kind
                    }
                }
            }
            Heading { text: qsTr("What needs to be changed?") }
            Rectangle {
                width: parent.width
                height: Math.max(2 * Theme.largeTouch, words.implicitHeight + 2 * Theme.gap)
                radius: Theme.radius
                color: Theme.field
                border.color: words.activeFocus ? Theme.accent : Theme.line
                border.width: words.activeFocus ? 2 : 1
                TextEdit {
                    id: words
                    objectName: "feedbackText"
                    anchors { fill: parent; margins: Theme.gap }
                    wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.PlainText
                    selectByMouse: true
                    color: Theme.ink
                    font.family: Theme.family
                    font.pixelSize: Theme.px(18)
                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("What needs to be changed?")
                }
            }
            Heading {
                visible: view.box.things.length > 0
                text: qsTr("What is it about?")
            }
            Flow {
                width: parent.width
                spacing: Theme.gap
                Repeater {
                    model: view.box.things
                    Choice {
                        required property string modelData
                        objectName: "thing-" + modelData
                        text: modelData
                        open: view.about.indexOf(modelData) >= 0
                        onClicked: view.toggle(modelData)
                    }
                }
            }
            InputField {
                id: who
                objectName: "feedbackName"
                width: parent.width
                hint: qsTr("Your name, if you want an answer")
            }
            Text {
                width: parent.width
                visible: !view.box.hasShop
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: qsTr("This device has no shop folder yet, so the note stays here until someone chooses it.")
                color: Theme.quiet
                font.family: Theme.family
                font.pixelSize: Theme.px(16)
            }
            PanelButton {
                visible: !view.box.hasShop
                text: qsTr("Shop folder")
                onClicked: view.shopFolderWanted()
            }
        }
    }

    Item {
        id: foot
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.gap }
        height: Math.max(sendButton.implicitHeight, trouble.implicitHeight)
        PanelButton {
            id: cancelButton
            objectName: "cancelFeedbackButton"
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            height: Theme.largeTouch
            text: qsTr("Cancel")
            onClicked: view.box.cancel()
        }
        Text {
            id: trouble
            anchors { left: cancelButton.right; right: sendButton.left; margins: Theme.gap; verticalCenter: parent.verticalCenter }
            horizontalAlignment: Text.AlignRight
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: view.box.problem
            color: Theme.emphasis
            font.family: Theme.family
            font.pixelSize: Theme.px(18)
            font.weight: Font.DemiBold
        }
        StepButton {
            id: sendButton
            objectName: "sendFeedbackButton"
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            text: qsTr("Send")
            onClicked: view.box.send(view.kind, words.text, view.about, who.text, marks)
        }
    }
}
