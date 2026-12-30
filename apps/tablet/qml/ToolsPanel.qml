import QtQuick

// What the operator needs for this step.
Panel {
    id: panel
    property var tools: []
    title: qsTr("Tools")

    Text {
        visible: panel.tools.length === 0
        width: parent.width
        wrapMode: Text.Wrap
        text: qsTr("No tools are needed for this step.")
        color: Theme.quiet
        font.pixelSize: 18
    }
    Repeater {
        model: panel.tools
        Text {
            required property var modelData
            width: parent.width
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: (modelData.count > 1 ? modelData.count + " x " : "") + modelData.name + (modelData.setting ? ", " + modelData.setting : "")
            color: Theme.ink
            font.pixelSize: 18
        }
    }
}
