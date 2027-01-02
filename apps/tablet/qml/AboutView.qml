import QtQuick

// The version, the open source software in the app, and the license texts. Covers everything until it is closed.
Rectangle {
    id: view
    property string license: "" // The one whose text is shown
    readonly property AboutInfo info: AboutInfo {}

    function show() {
        license = ""
        visible = true
    }

    visible: false
    color: Theme.page

    component Words: Text {
        width: parent ? parent.width : 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(18)
    }

    MouseArea { // Nothing below gets a touch or the wheel.
        anchors.fill: parent
        onWheel: (wheel) => wheel.accepted = true
    }
    Row {
        id: buttons
        anchors { right: parent.right; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap
        PanelButton {
            objectName: "aboutBack"
            visible: view.license !== ""
            text: qsTr("Back")
            onClicked: view.license = ""
        }
        PanelButton {
            objectName: "aboutClose"
            text: qsTr("Close")
            onClicked: view.visible = false
        }
    }
    Image {
        id: icon
        objectName: "aboutIcon"
        anchors { left: parent.left; verticalCenter: heading.verticalCenter; leftMargin: 2 * Theme.gap }
        visible: view.license === ""
        width: visible ? Theme.touch : 0
        height: Theme.touch
        sourceSize: Qt.size(2 * Theme.touch, 2 * Theme.touch)
        source: "qrc:/icons/operator.svg"
    }
    Words {
        id: heading
        anchors { left: icon.visible ? icon.right : parent.left; right: buttons.left; top: parent.top; margins: 2 * Theme.gap }
        width: undefined
        text: view.license !== "" ? view.license : qsTr("Spark Assembler Operator")
        font.pixelSize: Theme.px(28)
        font.weight: Font.DemiBold
    }

    ListView {
        id: overview
        objectName: "aboutList"
        anchors { left: parent.left; right: parent.right; top: heading.bottom; bottom: parent.bottom; margins: 2 * Theme.gap }
        visible: view.license === ""
        clip: true
        spacing: Theme.gap
        boundsBehavior: Flickable.StopAtBounds
        model: view.visible ? view.info.software : []
        header: Column {
            // It gets its height after the list has its place, and would be partly hidden above it.
            onHeightChanged: overview.positionViewAtBeginning()
            width: overview.width
            spacing: Theme.gap
            bottomPadding: 2 * Theme.gap
            Logo { objectName: "aboutLogo" }
            Words {
                objectName: "aboutVersion"
                text: qsTr("Version %1").arg(view.info.version)
            }
            Words { text: view.info.text }
        }
        delegate: Column {
            id: entry
            required property var modelData
            width: overview.width
            Words {
                text: entry.modelData.name
                font.weight: Font.DemiBold
            }
            Words {
                text: entry.modelData.details
                color: Theme.quiet
            }
            Words { text: entry.modelData.use }
        }
        footer: Column {
            width: overview.width
            spacing: Theme.gap
            topPadding: 2 * Theme.gap
            Words {
                text: qsTr("License texts")
                font.pixelSize: Theme.px(22)
                font.weight: Font.DemiBold
            }
            Words {
                visible: view.info.licenses.length === 0
                text: qsTr("They are in the folder \"licenses\" of the download. This copy of the program does not have it.")
            }
            Flow {
                width: parent.width
                spacing: 8
                Repeater {
                    model: view.info.licenses
                    PanelButton {
                        required property string modelData
                        objectName: "license-" + modelData
                        text: modelData
                        onClicked: view.license = modelData
                    }
                }
            }
        }
    }
    ListView {
        id: licenseLines
        objectName: "licenseLines"
        anchors.fill: overview
        visible: view.license !== ""
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: view.license !== "" ? view.info.linesOf(view.license) : []
        delegate: Words {
            required property string modelData
            width: licenseLines.width
            text: modelData
            font.pixelSize: Theme.px(16)
        }
    }
}
