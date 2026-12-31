import QtQuick

// The drawings of the step, beside the model. Two fingers or the wheel zoom, one finger moves the paper.
Rectangle {
    id: panel
    property var drawings: [] // Each with source, caption, page and pages
    property int shown: 0
    property int page: 1
    readonly property var drawing: shown < drawings.length ? drawings[shown] : null

    radius: Theme.radius
    color: Theme.panel
    border.color: Theme.line

    function show(place) {
        shown = place
        page = place < drawings.length ? drawings[place].page : 1 // `drawing` may still be the one of the last step.
        paper.zoom = 1
    }
    onDrawingsChanged: show(0)

    Row {
        id: names // Only when there are more drawings
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.gap }
        spacing: Theme.gap
        visible: panel.drawings.length > 1
        height: visible ? Theme.touch : 0
        clip: true
        Repeater {
            model: panel.drawings
            PanelButton {
                required property var modelData
                required property int index
                width: Math.min(implicitWidth, (names.width - (panel.drawings.length - 1) * Theme.gap) / panel.drawings.length)
                text: modelData.caption ? modelData.caption : qsTr("Drawing %1").arg(index + 1)
                open: panel.shown === index
                onClicked: panel.show(index)
            }
        }
    }

    Flickable {
        id: paper
        anchors { left: parent.left; right: parent.right; top: names.bottom; bottom: bar.top; margins: Theme.gap }
        property real zoom: 1
        readonly property real shape: image.implicitWidth > 0 ? image.implicitHeight / image.implicitWidth : 0.7
        readonly property real wholeWidth: Math.max(1, Math.min(width, height / shape))
        contentWidth: Math.max(width, wholeWidth * zoom)
        contentHeight: Math.max(height, wholeWidth * zoom * shape)
        clip: true

        function zoomBy(factor, at) {
            const wanted = Math.max(1, Math.min(8, zoom * factor))
            const change = wanted / zoom
            zoom = wanted
            contentX = Math.max(0, Math.min(contentWidth - width, (contentX + at.x) * change - at.x))
            contentY = Math.max(0, Math.min(contentHeight - height, (contentY + at.y) * change - at.y))
            sharpen.restart()
        }

        Image {
            id: image
            objectName: "drawingPage"
            anchors.centerIn: parent
            width: paper.wholeWidth * paper.zoom
            height: width * paper.shape
            source: panel.drawing ? panel.drawing.source + panel.page : ""
            sourceSize.width: 1600
            asynchronous: true
            retainWhileLoading: true
            Accessible.role: Accessible.Graphic
            Accessible.name: panel.drawing && panel.drawing.caption ? panel.drawing.caption : qsTr("Drawing")
        }
        PinchHandler {
            target: null
            onScaleChanged: (delta) => paper.zoomBy(delta, Qt.point(centroid.position.x - paper.contentX, centroid.position.y - paper.contentY))
        }
        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (event) => paper.zoomBy(Math.pow(1.0015, event.angleDelta.y), Qt.point(event.x - paper.contentX, event.y - paper.contentY))
        }
        TapHandler {
            onDoubleTapped: {
                paper.zoom = 1
                paper.returnToBounds()
                sharpen.restart()
            }
        }
    }
    Timer {
        id: sharpen // Draws the page again with more detail, once the zoom rests
        interval: 250
        onTriggered: image.sourceSize.width = Math.max(1600, Math.min(6000, image.width * Screen.devicePixelRatio))
    }

    Row {
        id: bar
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; margins: Theme.gap }
        spacing: Theme.gap
        visible: panel.drawing !== null && panel.drawing.pages > 1
        height: visible ? Theme.touch : 0
        PanelButton {
            text: "\u2039"
            Accessible.name: qsTr("Previous page")
            onClicked: panel.page = Math.max(1, panel.page - 1)
        }
        Text {
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            text: panel.drawing ? qsTr("Page %1 of %2").arg(panel.page).arg(panel.drawing.pages) : ""
            color: Theme.ink
            font.family: Theme.family
            font.pixelSize: Theme.px(18)
        }
        PanelButton {
            text: "\u203a"
            Accessible.name: qsTr("Next page")
            onClicked: panel.page = Math.min(panel.drawing.pages, panel.page + 1)
        }
    }
}
