pragma Singleton
import QtQuick

// Colors and sizes of the tablet app. See docs/tablet_design.md.
QtObject {
    readonly property color page: "#eef1f5"
    readonly property color panel: "#fcffffff"
    readonly property color line: "#d9dee5"
    readonly property color ink: "#1c2430"
    readonly property color quiet: "#5a6573"
    readonly property color accent: "#1f6fe5"
    readonly property color accentPressed: "#1a5fc4"
    readonly property color warning: "#fbd5d2"
    readonly property color caution: "#fdeebf"
    readonly property color good: "#d5efdc"
    readonly property int touch: 46 // The smallest size that a finger hits reliably
    readonly property int largeTouch: 64 // For what operators use with gloves
    readonly property int gap: 12
    readonly property int radius: 12
}
