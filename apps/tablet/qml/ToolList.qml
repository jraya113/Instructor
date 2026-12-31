import QtQuick

// What the operator needs for this step: fixtures, screws with their torque, and tools.
Column {
    id: list
    property var fasteners: []
    property var tools: []
    property var fixtures: [] // Names
    signal pictureTapped(var picture)
    spacing: Theme.gap
    visible: tools.length + fasteners.length + fixtures.length > 0

    component Line: Text {
        width: parent ? parent.width : 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
    }
    // Such as "2 x Hex bit, 5 mm"
    function counted(count, parts) {
        return (count > 1 ? count + " x " : "") + parts.filter(part => part).join(", ")
    }

    Line {
        objectName: "fixtures"
        visible: list.fixtures.length > 0
        text: qsTr("Fixtures")
        font.weight: Font.DemiBold
    }
    Repeater {
        model: list.fixtures
        Line {
            required property string modelData
            text: modelData
        }
    }
    Line {
        visible: list.tools.length > 0
        text: qsTr("Tools")
        font.weight: Font.DemiBold
    }
    Repeater {
        model: list.tools
        Row {
            id: tool
            required property var modelData
            readonly property bool hasPicture: modelData.picture !== ""
            width: parent.width
            spacing: Theme.gap
            Image {
                id: picture
                visible: tool.hasPicture
                width: 128
                height: 96
                source: tool.modelData.picture
                sourceSize.width: 256
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                Accessible.role: Accessible.Button
                Accessible.name: tool.modelData.name
                TapHandler { onTapped: list.pictureTapped({ source: tool.modelData.picture, caption: tool.modelData.name }) }
            }
            Text {
                width: parent.width - (tool.hasPicture ? picture.width + parent.spacing : 0)
                anchors.verticalCenter: parent.verticalCenter
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: list.counted(tool.modelData.count, [tool.modelData.name, tool.modelData.setting])
                color: Theme.ink
                font.family: Theme.family
                font.pixelSize: Theme.px(18)
            }
        }
    }
    Line {
        visible: list.fasteners.length > 0
        text: qsTr("Fasteners")
        font.weight: Font.DemiBold
    }
    Repeater {
        model: list.fasteners
        Line {
            required property var modelData
            text: list.counted(modelData.count, [modelData.name, modelData.size, modelData.torque])
        }
    }
}
