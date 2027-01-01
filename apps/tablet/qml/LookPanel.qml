import QtQuick

// How the screen looks on this device: colors, text size and font. Everything changes at once.
Panel {
    id: panel
    signal closed()
    signal aboutWanted()
    title: qsTr("Display")
    color: Theme.field // The list of steps must not show through.

    component Heading: Text {
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
        font.weight: Font.DemiBold
    }
    // One of a few values
    component Choices: Flow {
        id: choices
        property var all: [] // Each with name and value
        property var chosen
        signal wanted(var value)
        width: parent.width
        spacing: 8
        Repeater {
            model: choices.all
            PanelButton {
                required property var modelData
                objectName: "look-" + modelData.value
                width: Math.min(implicitWidth, choices.width)
                text: modelData.name
                open: choices.chosen === modelData.value
                onClicked: choices.wanted(modelData.value)
            }
        }
    }

    Heading { text: qsTr("Colors") }
    Choices {
        all: Appearance.schemes
        chosen: Appearance.scheme
        onWanted: (value) => Appearance.scheme = value
    }

    Heading { text: qsTr("Main color") }
    Flow {
        width: parent.width
        spacing: 8
        PanelButton {
            text: qsTr("Usual")
            open: Appearance.mainColor === ""
            onClicked: Appearance.mainColor = ""
        }
        Repeater {
            model: Appearance.mainColors
            Rectangle {
                id: swatch
                required property var modelData // With name and value
                readonly property bool isChosen: Appearance.mainColor === modelData.value
                objectName: "color-" + modelData.value
                width: Theme.touch
                height: Theme.touch
                radius: width / 2
                color: modelData.value
                border.width: isChosen ? 4 : 1
                border.color: isChosen ? Theme.ink : Theme.line
                Accessible.role: Accessible.Button
                Accessible.name: modelData.name
                Accessible.onPressAction: Appearance.mainColor = modelData.value
                TapHandler { onTapped: Appearance.mainColor = swatch.modelData.value }
            }
        }
    }

    Heading { text: qsTr("Text size") }
    Choices {
        all: [{ name: qsTr("Normal"), value: 100 }, { name: qsTr("Large"), value: 120 }, { name: qsTr("Very large"), value: 140 }]
        chosen: Appearance.textPercent
        onWanted: (value) => Appearance.textPercent = value
    }

    Heading { text: qsTr("Font") }
    PanelButton {
        width: parent.width
        text: qsTr("As in the instruction")
        open: Appearance.font === ""
        onClicked: Appearance.font = ""
    }
    Rectangle {
        width: parent.width
        height: 5 * Theme.touch
        radius: Theme.radius
        color: "transparent"
        border.color: Theme.line
        ListView {
            objectName: "fontList"
            anchors { fill: parent; margins: 4 }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: Appearance.fonts
            Component.onCompleted: positionViewAtIndex(Math.max(0, Appearance.fonts.indexOf(Appearance.font)), ListView.Center)
            delegate: Rectangle {
                id: row
                required property string modelData
                readonly property bool isChosen: Appearance.font === modelData
                width: ListView.view.width
                height: Theme.touch
                radius: 8
                color: isChosen ? Theme.accent : "transparent"
                Accessible.role: Accessible.Button
                Accessible.name: modelData
                Accessible.onPressAction: Appearance.font = modelData
                Text {
                    anchors { fill: parent; leftMargin: Theme.gap; rightMargin: Theme.gap }
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: row.modelData
                    color: row.isChosen ? Theme.accentInk : Theme.ink
                    font.family: row.modelData // So that everyone sees what they choose
                    font.pixelSize: Theme.px(18)
                }
                TapHandler { onTapped: Appearance.font = row.modelData }
            }
        }
    }
    PanelButton {
        objectName: "aboutButton"
        text: qsTr("About Spark Assembler")
        onClicked: panel.aboutWanted()
    }
    PanelButton {
        text: qsTr("Close")
        onClicked: panel.closed()
    }
}
