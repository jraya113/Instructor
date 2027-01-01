import QtQuick
import QtQuick.Dialogs

Window {
    id: window
    width: 1280
    height: 800
    minimumWidth: 640
    minimumHeight: 480
    visible: true
    title: preview.active ? qsTr("Preview — Spark Assembler") : qsTr("Spark Assembler")
    color: Theme.page

    property bool playing: false // Goes through the steps by itself
    property int shownStep: 0
    property var shownVideo: null // With name and caption
    property bool remindOfChecks: false
    // Both are at the right, the drawing above the instruction. On a narrow screen they would cover the model.
    property bool showInstruction: isWide
    property bool showDrawing: false
    readonly property bool isDrawingOpen: showDrawing && player.drawings.length > 0
    readonly property bool isPanelOpen: showInstruction || isDrawingOpen
    readonly property bool hasRoomForBoth: isWide && height > 600
    onHasRoomForBothChanged: if (!hasRoomForBoth && showInstruction) showDrawing = false
    readonly property bool isWide: width > 900
    readonly property real panelWidth: isDrawingOpen && isWide ? (width - 3 * Theme.gap) / 2 : sideWidth
    readonly property real sideWidth: Math.min(380 * Theme.widthScale, width - 2 * Theme.gap) // Of the panels at the sides
    property bool showHelp: false
    property bool showLook: false // How the screen looks
    property bool showManual: false
    property bool showSteps: isWide // On a narrow screen the list would cover the model.
    readonly property real stepsWidth: 260 * Theme.widthScale

    // Opens "instruction" or "drawing" beside the other one when there is room, and closes both for "".
    function showPanel(name) {
        if (name === "drawing" && player.drawings.length === 0) {
            return
        }
        window.showInstruction = name === "instruction" || (name === "drawing" && window.hasRoomForBoth && window.showInstruction)
        window.showDrawing = name === "drawing" || (name === "instruction" && window.hasRoomForBoth && window.showDrawing)
    }

    // Shows how the parts of the step come to their places and change their shapes, one movement after the other.
    function playMovement() {
        arriving.duration = 1500 * model.legs()
        arriving.restart()
    }

    // Going on needs all checks of the step, also when a voice asks for it.
    function goTo(step) {
        if (checklists.open || feedback.open || window.showManual) {
            return
        }
        window.playing = false
        const wanted = step === 0 ? player.count : step
        if (wanted > player.step && (player.openChecks > 0 || player.waitsFor.length > 0)) {
            window.remindOfChecks = true
            window.showPanel("instruction")
        } else {
            player.goTo(wanted)
        }
    }

    // Begins a note to the author. The picture for it has to be made before anything on the screen changes.
    function report() {
        window.playing = false
        feedback.begin(model)
        window.shownVideo = null
        arriving.complete()
    }

    // The operator marked this place of the screen, from 0 to 1. When the model is there, the note is about that part.
    function findMarked(x, y) {
        const place = model.mapFromItem(null, x * window.width, y * window.height)
        const isCovered = pictureView.visible || (window.isPanelOpen && !window.isWide)
        if (!isCovered && y * window.height > leftButtons.y + leftButtons.height) {
            model.findPart(place.x, place.y)
        }
    }

    function finishUnit() {
        window.playing = false
        if (player.openChecks > 0 || player.waitsFor.length > 0) {
            window.remindOfChecks = true
            window.showPanel("instruction")
        } else {
            checklists.finishUnit()
        }
    }

    VoiceInput {
        id: voice
        onlyStop: player.playingClip !== "" || window.shownVideo !== null
        onNextWanted: if (player.step < player.count) window.goTo(player.step + 1)
        onPreviousWanted: if (player.step > 1) window.goTo(player.step - 1)
        onStepWanted: (step) => window.goTo(step)
        onPlayWanted: window.playMovement()
        onStopWanted: {
            window.playing = false
            window.shownVideo = null
            player.stopClip()
            arriving.complete()
        }
        onFitWanted: model.fit()
        onZoomWanted: (factor) => model.zoom(factor)
        onTurnWanted: (right, down) => model.turn(right * model.height, down * model.height)
        onPanelWanted: (name) => {
            window.showPanel(name)
            window.showHelp = false
        }
        onCheckDone: {
            if (checklists.open) {
                checklists.okNext()
                return
            }
            window.showPanel("instruction")
            player.tickNextCheck()
        }
        onHelpWanted: {
            window.showLook = false
            window.showHelp = true
        }
    }

    ChecklistRunner {
        id: checklists
        player: player
    }

    PreviewLink { // Only at work when Author has started this program to preview an instruction
        id: preview
        player: player
        checklists: checklists
        onRequested: {
            window.shownVideo = null
            pictureView.picture = null
            window.showManual = false
            if (window.visibility === Window.Minimized) {
                window.showNormal()
            }
            window.raise()
            window.requestActivate()
        }
        onAuthorLeft: Qt.quit()
    }

    FeedbackBox {
        id: feedback
        player: player
    }

    Player {
        id: player
        Component.onCompleted: Appearance.player = player // Its instruction can bring a look of its own.
        onProjectChanged: {
            window.playing = false
            window.shownStep = 0
        }
        onStepChanged: {
            // Parts fly in on the way forward. Going back shows the step at once.
            if (step > window.shownStep) {
                window.playMovement()
            } else {
                arriving.stop()
                model.arrival = 1
            }
            window.shownStep = step
            window.remindOfChecks = false
            if (hasWarning || waitsFor.length > 0 || (step === 1 && notShown !== "")) { // Nobody may miss a warning.
                window.showPanel("instruction")
            } else if (!window.isWide && drawings.length === 0) {
                window.showDrawing = false // Otherwise it comes back with the next step that has one.
            }
        }
    }

    ModelItem {
        id: model
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: steps.top; bottomMargin: Theme.gap }
        // An open panel must not cover the model.
        anchors.leftMargin: stepList.visible && window.isWide ? window.stepsWidth + 2 * Theme.gap : 0
        anchors.rightMargin: panelButtons.visible && window.isPanelOpen && window.isWide ? window.panelWidth + 2 * Theme.gap : 0
        visible: player.hasProject
        player: player
        onPartFound: (name) => { if (feedback.open) feedbackView.choose(name) }
    }
    NumberAnimation {
        id: arriving
        target: model
        property: "arrival"
        from: 0
        to: 1
    }
    Timer {
        running: window.playing && !arriving.running && player.playingClip === "" && window.shownVideo === null
        interval: 1500 // To look at the step
        onTriggered: {
            if (player.step < player.count) {
                player.next()
            } else {
                window.playing = false
            }
        }
    }
    GestureSurface {
        anchors.fill: model
        enabled: player.hasProject
        view: model
    }

    Logo {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: message.top; bottomMargin: 2 * Theme.gap }
        visible: !player.hasProject && !preview.active && y > leftButtons.y + leftButtons.height // Not behind the buttons
    }
    Text {
        id: message
        anchors { left: parent.left; right: parent.right; margins: 40; verticalCenter: parent.verticalCenter }
        visible: text.length > 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: player.busy || (preview.active && !player.hasProject && !player.problem) ? qsTr("Opening...") : player.problem ? player.problem : player.hasProject ? "" : qsTr("Open a work instruction to begin.")
        color: Theme.quiet
        font.family: Theme.family
        font.pixelSize: Theme.px(22)
    }

    Flow { // Goes on in a second line when the text is large
        id: leftButtons
        anchors { left: parent.left; right: panelButtons.left; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap
        Rectangle { // Nobody may take it for real work, because nothing is recorded.
            objectName: "previewSign"
            visible: preview.active
            width: previewText.implicitWidth + 2 * 18
            height: Math.max(Theme.touch, previewText.implicitHeight + Theme.gap)
            radius: Theme.radius
            color: Theme.caution
            Text {
                id: previewText
                anchors.centerIn: parent
                text: qsTr("Preview")
                color: Theme.noteInk
                font.family: Theme.family
                font.pixelSize: Theme.px(18)
                font.weight: Font.DemiBold
            }
        }
        PanelButton {
            objectName: "openButton"
            visible: !preview.active || player.title !== ""
            width: Math.min(implicitWidth, leftButtons.width)
            text: player.title ? player.title : qsTr("Open")
            onClicked: if (!preview.active) files.open()
        }
        PanelButton { // Later it is under "Display", to keep the row short.
            visible: !player.hasProject
            text: qsTr("About")
            onClicked: about.show()
        }
        PanelButton {
            objectName: "placeButton"
            visible: player.placeName !== ""
            text: player.placeName
            onClicked: player.changePlace()
        }
        PanelButton {
            objectName: "stepsButton"
            visible: player.count > 0
            text: qsTr("Steps")
            open: window.showSteps
            onClicked: window.showSteps = !window.showSteps
        }
        PanelButton { // The checklists of the shift need a folder that the shop shares.
            objectName: "shiftButton"
            visible: checklists.usesShifts
            text: checklists.hasShop ? qsTr("End shift") : qsTr("Shop folder")
            onClicked: checklists.hasShop ? checklists.endShift() : shopFolder.open()
        }
        PanelButton {
            visible: player.hasProject
            text: qsTr("Fit view")
            onClicked: model.fit()
        }
        PanelButton {
            objectName: "homeButton"
            visible: player.hasProject
            text: qsTr("Home view")
            onClicked: model.home()
        }
        PanelButton {
            objectName: "playButton"
            visible: player.count > 0
            text: window.playing ? qsTr("Stop") : qsTr("Play")
            open: window.playing
            onClicked: {
                window.playing = !window.playing
                if (window.playing) {
                    window.playMovement()
                }
            }
        }
        PanelButton {
            objectName: "voiceButton"
            isLarge: true
            visible: player.count > 0
            text: voice.listening ? qsTr("Listening") : qsTr("Voice")
            open: voice.listening
            onClicked: voice.toggle()
        }
        PanelButton {
            objectName: "reportButton"
            isLarge: true
            visible: player.count > 0 && !preview.active
            text: qsTr("Report a problem")
            onClicked: window.report()
        }
        PanelButton {
            objectName: "lookButton"
            text: qsTr("Display")
            open: window.showLook
            onClicked: {
                window.showHelp = false
                window.showLook = !window.showLook
            }
        }
        PanelButton {
            objectName: "manualButton"
            text: qsTr("Help")
            onClicked: {
                window.playing = false
                window.showManual = true
            }
        }
    }
    Rectangle { // What was heard, or why the microphone does not work
        anchors { horizontalCenter: model.horizontalCenter; bottom: steps.top; bottomMargin: Theme.gap }
        visible: voice.status !== "" && player.count > 0
        width: Math.min(heard.implicitWidth + 2 * Theme.gap, model.width - 2 * Theme.gap)
        height: Math.max(Theme.touch, heard.implicitHeight + Theme.gap)
        radius: Theme.radius
        color: Theme.panel
        border.color: Theme.line
        Text {
            id: heard
            anchors { fill: parent; leftMargin: Theme.gap; rightMargin: Theme.gap }
            verticalAlignment: Text.AlignVCenter
            text: voice.status
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Theme.ink
            font.family: Theme.family
            font.pixelSize: Theme.px(18)
        }
    }
    Row {
        id: panelButtons
        anchors { right: parent.right; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap
        visible: player.count > 0
        PanelButton {
            objectName: "drawingButton"
            visible: player.drawings.length > 0
            text: player.drawings.length > 1 ? qsTr("Drawings (%1)").arg(player.drawings.length) : qsTr("Drawing")
            open: window.isDrawingOpen
            onClicked: open ? window.showDrawing = false : window.showPanel("drawing")
        }
        PanelButton {
            objectName: "instructionButton"
            text: qsTr("Instruction")
            open: window.showInstruction
            onClicked: open ? window.showInstruction = false : window.showPanel("instruction")
        }
    }
    DrawingPanel {
        objectName: "drawingPanel"
        anchors { right: parent.right; top: panelButtons.bottom; bottom: window.showInstruction ? instruction.top : steps.top; margins: Theme.gap }
        width: window.isWide ? window.panelWidth : window.width - 2 * Theme.gap
        visible: panelButtons.visible && window.isDrawingOpen
        drawings: player.drawings
    }
    InstructionPanel {
        id: instruction
        objectName: "instructionPanel"
        readonly property real topPlace: panelButtons.y + panelButtons.height + Theme.gap
        readonly property real room: steps.y - topPlace - Theme.gap
        readonly property bool isBelowDrawing: window.isDrawingOpen && window.hasRoomForBoth
        anchors { right: parent.right; rightMargin: Theme.gap }
        y: isBelowDrawing ? steps.y - Theme.gap - height : topPlace
        width: isBelowDrawing ? window.panelWidth : window.sideWidth
        maximumHeight: isBelowDrawing ? room * 0.45 : room
        visible: panelButtons.visible && window.showInstruction
        text: player.text
        notShown: player.notShown
        hiddenParts: player.hiddenParts
        notes: player.notes
        doneChecks: player.doneChecks
        waitsFor: player.waitsFor
        onFinishedConfirmed: player.confirmFinished()
        operatorNotes: feedback.notes
        remind: window.remindOfChecks
        onCheckTapped: (note) => player.notes[note].asks ? checklists.askForStep() : player.toggleCheck(note)
        tools: player.tools
        fixtures: player.step === 1 ? player.fixtures : [] // They have to be there before the work begins.
        fasteners: player.fasteners
        pictures: player.pictures
        onPictureTapped: (picture) => pictureView.picture = picture
        clips: player.clips
        playingClip: player.playingClip
        clipProblem: player.clipProblem
        onClipTapped: (clip) => {
            if (clip.isVideo) {
                window.shownVideo = clip
            } else if (player.playingClip === clip.name) {
                player.stopClip()
            } else {
                player.playClip(clip.name)
            }
        }
    }

    StepBar {
        id: steps
        onFinished: window.finishUnit()
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.gap }
        title: player.stepTitle
        phase: player.phase
        step: player.step
        count: player.count
        onPrevious: window.goTo(player.step - 1)
        onNext: window.goTo(player.step + 1)
    }
    StepList {
        id: stepList
        objectName: "stepPanel"
        anchors { left: parent.left; top: leftButtons.bottom; bottom: steps.top; margins: Theme.gap }
        width: window.stepsWidth
        visible: window.showSteps && player.count > 0
        titles: player.stepTitles
        phaseStarts: player.phaseStarts
        step: player.step
        doneSteps: player.doneSteps
        onStepTapped: (step) => {
            window.goTo(step)
            if (!window.isWide) {
                window.showSteps = false
            }
        }
    }
    HelpPanel {
        anchors { left: parent.left; top: leftButtons.bottom; margins: Theme.gap }
        width: window.sideWidth
        maximumHeight: steps.y - y - Theme.gap
        visible: window.showHelp && player.count > 0
        examples: voice.examples
        onClosed: window.showHelp = false
    }
    LookPanel {
        objectName: "lookPanel"
        anchors { left: parent.left; top: leftButtons.bottom; margins: Theme.gap }
        width: window.sideWidth
        maximumHeight: steps.y - y - Theme.gap
        visible: window.showLook
        onClosed: window.showLook = false
        onAboutWanted: about.show()
    }

    PlaceView {
        objectName: "placeView"
        anchors.fill: parent
        visible: player.needsPlace
        places: player.places
        onChosen: (station, place) => player.choosePlace(station, place)
    }

    ChecklistView {
        objectName: "checklistView"
        anchors.fill: parent
        visible: checklists.open
        runner: checklists
        onOtherFileWanted: files.open()
    }
    MessageBox { // What went wrong with the shop folder, or which steps are still open
        id: trouble
        anchors { horizontalCenter: parent.horizontalCenter; bottom: steps.top; bottomMargin: Theme.gap }
        visible: text !== "" && !checklists.open && player.hasProject
        text: checklists.problem
    }
    MessageBox { // The unit is finished. Where its record is stays on the screen until the work goes on
        objectName: "unitResult"
        anchors { horizontalCenter: parent.horizontalCenter; bottom: trouble.visible ? trouble.top : steps.top; bottomMargin: Theme.gap }
        visible: text !== "" && !checklists.open && feedback.result === ""
        text: checklists.result
        color: Theme.good
        TapHandler { onTapped: checklists.forgetResult() }
    }

    PictureView {
        id: pictureView
        objectName: "pictureView"
        roomAbove: reportAbove.height + 2 * Theme.gap
        anchors.fill: parent
    }

    Loader { // Only while a video is shown, because it loads the whole media library
        id: videoLoader
        readonly property Player stepPlayer: player // Inside of the view, `player` is its own property.
        anchors.fill: parent
        active: window.shownVideo !== null
        sourceComponent: VideoView {
            player: videoLoader.stepPlayer
            clip: window.shownVideo
            roomAbove: reportAbove.height + 2 * Theme.gap
            onClosed: window.shownVideo = null
        }
    }

    PanelButton { // Over a picture or a video, which cover the other one
        id: reportAbove
        objectName: "reportAboveButton"
        anchors { right: parent.right; top: parent.top; margins: Theme.gap }
        isLarge: true
        visible: (pictureView.visible || window.shownVideo !== null) && !preview.active
        text: qsTr("Report a problem")
        onClicked: window.report()
    }
    FeedbackView {
        id: feedbackView
        objectName: "feedbackView"
        anchors.fill: parent
        visible: feedback.open
        box: feedback
        onMarked: (x, y) => window.findMarked(x, y)
        onShopFolderWanted: shopFolder.open()
    }
    MessageBox { // What became of the note
        anchors { horizontalCenter: parent.horizontalCenter; bottom: steps.top; bottomMargin: Theme.gap }
        visible: text !== "" && !feedback.open
        text: feedback.result
        color: Theme.good
    }

    Loader { // Only while it is open, because it takes time to lay out the text
        id: manualLoader
        anchors.fill: parent
        active: window.showManual
        sourceComponent: ManualView {
            objectName: "manualView"
            onClosed: window.showManual = false
        }
    }
    AboutView {
        id: about
        objectName: "aboutView"
        anchors.fill: parent
    }

    FolderDialog {
        id: shopFolder
        title: qsTr("Folder for the checklists, records and feedback of the shop")
        onAccepted: {
            checklists.setShopFolder(selectedFolder)
            feedback.refresh()
        }
    }
    FileDialog {
        id: files
        title: qsTr("Open")
        nameFilters: [qsTr("Work instructions (*.winst)"), qsTr("3D models (*.step *.stp *.iges *.igs *.brep *.brp *.stl *.3mf *.obj *.ply *.glb *.gltf *.fbx *.SPARK *.AD_PRT *.AD_ASM *.ipt)"), qsTr("All files (*)")]
        onAccepted: player.open(selectedFile)
    }
}
