import QtQuick

// The user manual over the whole screen. It opens at the chapter for operators.
Rectangle {
    id: view
    signal closed()
    property int page: manual.pageOf("operator")
    readonly property bool isWide: width > 900
    property bool showContents: isWide // On a narrow screen the list and the text take turns.

    function show(page) {
        view.page = page
        view.showContents = view.isWide
        scroller.contentY = 0
    }

    color: Theme.page
    ManualPages { id: manual }
    MouseArea { // Keeps touches and the wheel away from what is below.
        anchors.fill: parent
        onWheel: (wheel) => wheel.accepted = true
    }

    PanelButton {
        id: contentsButton
        objectName: "manualContentsButton"
        anchors { left: parent.left; top: parent.top; margins: Theme.gap }
        visible: !view.isWide
        text: qsTr("Contents")
        open: view.showContents
        onClicked: view.showContents = !view.showContents
    }
    Text {
        anchors { left: view.isWide ? parent.left : contentsButton.right; right: closeButton.left; verticalCenter: closeButton.verticalCenter; margins: Theme.gap }
        text: qsTr("User manual")
        elide: Text.ElideRight
        color: Theme.ink
        font.family: Theme.family
        font.pixelSize: Theme.px(24)
        font.weight: Font.DemiBold
    }
    PanelButton {
        id: closeButton
        objectName: "manualCloseButton"
        anchors { right: parent.right; top: parent.top; margins: Theme.gap }
        isLarge: true
        text: qsTr("Close")
        onClicked: view.closed()
    }

    ListView {
        id: contents
        objectName: "manualPages"
        anchors { left: parent.left; top: closeButton.bottom; bottom: parent.bottom; margins: Theme.gap }
        width: view.isWide ? 320 * Theme.widthScale : view.width - 2 * Theme.gap
        visible: view.showContents
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: manual.pages
        currentIndex: view.page
        highlightMoveDuration: 0
        Component.onCompleted: positionViewAtIndex(view.page, ListView.Beginning)
        delegate: Rectangle {
            id: row
            required property var modelData // With id, title and isChapter
            required property int index
            readonly property bool isShown: view.page === index
            width: ListView.view.width
            height: Math.max(Theme.touch, label.implicitHeight + Theme.gap)
            radius: 8
            color: isShown ? Theme.accent : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: modelData.title
            Accessible.onPressAction: view.show(index)
            Text {
                id: label
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: row.modelData.isChapter ? 12 : 32; rightMargin: 12 }
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: row.modelData.title
                color: row.isShown ? Theme.accentInk : Theme.ink
                font.family: Theme.family
                font.pixelSize: Theme.px(18)
                font.weight: row.modelData.isChapter ? Font.DemiBold : Font.Normal
            }
            TapHandler { onTapped: view.show(row.index) }
        }
    }

    Rectangle {
        anchors { left: view.isWide ? contents.right : parent.left; right: parent.right; top: closeButton.bottom; bottom: parent.bottom; margins: Theme.gap }
        visible: view.isWide || !view.showContents
        radius: Theme.radius
        color: Theme.field
        border.color: Theme.line
        Flickable {
            id: scroller
            anchors { fill: parent; margins: 2 * Theme.gap }
            contentHeight: body.height + Theme.gap
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Text {
                id: body
                objectName: "manualText"
                width: Math.min(parent.width, 860 * Theme.widthScale) // Longer lines are hard to read.
                wrapMode: Text.Wrap
                textFormat: Text.RichText
                baseUrl: "qrc:/manual/"
                text: manual.text(view.page, width, Theme.family, Theme.px(18), Theme.line)
                color: Theme.ink
                linkColor: Theme.emphasis
                onLinkActivated: (link) => {
                    if (link.startsWith("#")) {
                        view.show(manual.pageOf(link.substring(1)))
                    } else {
                        Qt.openUrlExternally(link)
                    }
                }
            }
        }
    }
}
