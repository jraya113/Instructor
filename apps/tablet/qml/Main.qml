import QtQuick
import QtQuick.Dialogs

Window {
    id: window
    width: 1280
    height: 800
    minimumWidth: 640
    minimumHeight: 480
    visible: true
    title: qsTr("Instructor")
    color: Theme.page

    property string openPanel: "" // "tools", "instruction" or none

    Player {
        id: player
        onStepChanged: {
            if (hasWarning) { // Nobody may miss a warning.
                window.openPanel = "instruction"
            }
        }
    }

    ModelItem {
        id: model
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: steps.top; bottomMargin: Theme.gap }
        // An open panel must not cover the model.
        anchors.rightMargin: panelButtons.visible && window.openPanel !== "" && window.width > 900 ? 380 + 2 * Theme.gap : 0
        visible: player.hasProject
        player: player
    }
    GestureSurface {
        anchors.fill: model
        enabled: player.hasProject
        view: model
    }

    Text {
        anchors { left: parent.left; right: parent.right; margins: 40; verticalCenter: parent.verticalCenter }
        visible: text.length > 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: player.busy ? qsTr("Opening...") : player.problem ? player.problem : player.hasProject ? "" : qsTr("Open a work instruction to begin.")
        color: Theme.quiet
        font.pixelSize: 22
    }

    Row {
        anchors { left: parent.left; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap
        PanelButton {
            text: player.title ? player.title : qsTr("Open")
            onClicked: files.open()
        }
        PanelButton {
            visible: player.hasProject
            text: qsTr("Fit view")
            onClicked: model.fit()
        }
    }
    Row {
        id: panelButtons
        anchors { right: parent.right; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap
        visible: player.count > 0
        PanelButton {
            objectName: "toolsButton"
            text: player.tools.length > 0 ? qsTr("Tools (%1)").arg(player.tools.length) : qsTr("Tools")
            open: window.openPanel === "tools"
            onClicked: window.openPanel = open ? "" : "tools"
        }
        PanelButton {
            objectName: "instructionButton"
            text: qsTr("Instruction")
            open: window.openPanel === "instruction"
            onClicked: window.openPanel = open ? "" : "instruction"
        }
    }
    ToolsPanel {
        objectName: "toolsPanel"
        anchors { right: parent.right; top: panelButtons.bottom; margins: Theme.gap }
        width: Math.min(380, window.width - 2 * Theme.gap)
        maximumHeight: steps.y - y - Theme.gap
        visible: panelButtons.visible && window.openPanel === "tools"
        tools: player.tools
    }
    InstructionPanel {
        objectName: "instructionPanel"
        anchors { right: parent.right; top: panelButtons.bottom; margins: Theme.gap }
        width: Math.min(380, window.width - 2 * Theme.gap)
        maximumHeight: steps.y - y - Theme.gap
        visible: panelButtons.visible && window.openPanel === "instruction"
        text: player.text
        notes: player.notes
        pictures: player.pictures
        onPictureTapped: (picture) => pictureView.picture = picture
    }

    StepBar {
        id: steps
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.gap }
        title: player.stepTitle
        step: player.step
        count: player.count
        onPrevious: player.previous()
        onNext: player.next()
    }

    PictureView {
        id: pictureView
        anchors.fill: parent
    }

    FileDialog {
        id: files
        title: qsTr("Open")
        nameFilters: [qsTr("Work instructions (*.winst)"), qsTr("3D models (*.step *.stp *.iges *.igs *.brep *.brp *.SPARK)"), qsTr("All files (*)")]
        onAccepted: player.open(selectedFile)
    }
}
