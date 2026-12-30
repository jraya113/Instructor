import QtQuick

// What the operator needs for this step: screws with their torque, and tools.
Panel {
    id: panel
    property var fasteners: []
    property var tools: []
    signal pictureTapped(var picture)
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
        Row {
            id: tool
            required property var modelData
            readonly property bool hasPicture: modelData.picture !== ""
            width: parent.width
            spacing: Theme.gap
            Image {
                id: picture
                visible: tool.hasPicture
                width: 96
                height: 72
                source: tool.modelData.picture
                sourceSize.width: 192
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                Accessible.role: Accessible.Button
                Accessible.name: tool.modelData.name
                TapHandler { onTapped: panel.pictureTapped({ source: tool.modelData.picture, caption: tool.modelData.name }) }
            }
            Text {
                width: parent.width - (tool.hasPicture ? picture.width + parent.spacing : 0)
                anchors.verticalCenter: parent.verticalCenter
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: panel.counted(tool.modelData.count, [tool.modelData.name, tool.modelData.setting])
                color: Theme.ink
                font.pixelSize: 18
            }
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
