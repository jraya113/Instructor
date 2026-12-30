import QtQuick

// What the operator needs for this step: screws with their torque, and tools.
Panel {
    id: panel
    property var fasteners: []
    property var tools: []
    title: qsTr("Tools")

    component Line: Text {
        width: parent ? parent.width : 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: Theme.ink
        font.pixelSize: 18
    }
    // Such as "2 x Hex bit, 5 mm"
    function counted(count, parts) {
        return (count > 1 ? count + " x " : "") + parts.filter(part => part).join(", ")
    }

    Line {
        visible: panel.tools.length === 0 && panel.fasteners.length === 0
        text: qsTr("No tools are needed for this step.")
        color: Theme.quiet
    }
    Repeater {
        model: panel.tools
        Line {
            required property var modelData
            text: panel.counted(modelData.count, [modelData.name, modelData.setting])
        }
    }
    Line {
        visible: panel.fasteners.length > 0
        text: qsTr("Fasteners")
        font.weight: Font.DemiBold
    }
    Repeater {
        model: panel.fasteners
        Line {
            required property var modelData
            text: panel.counted(modelData.count, [modelData.name, modelData.size, modelData.torque])
        }
    }
}
