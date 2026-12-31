pragma Singleton
import QtQuick

// Colors, fonts and sizes of the tablet app. See docs/tablet_design.md, and docs/look.md for how the colors are chosen.
QtObject {
    readonly property color page: Appearance.colors.page
    readonly property color panel: Qt.alpha(Appearance.colors.panel, 0.99) // The model shows a little below it.
    readonly property color field: Appearance.colors.panel // To type into
    readonly property color line: Appearance.colors.line
    readonly property color ink: Appearance.colors.ink
    readonly property color quiet: Appearance.colors.quiet
    readonly property color accent: Appearance.colors.accent
    readonly property color accentPressed: Appearance.colors.accentPressed
    readonly property color accentInk: Appearance.colors.accentInk // Text on accent. Not "onAccent", because QML takes such names for signal handlers.
    readonly property color emphasis: Appearance.colors.emphasis // Text that stands out on a panel

    // The same in every look, because they have a meaning. All text on them is noteInk.
    readonly property color warning: Appearance.colors.warning
    readonly property color caution: Appearance.colors.caution
    readonly property color warningStrong: Appearance.colors.warningStrong // For borders, and the word itself
    readonly property color cautionStrong: Appearance.colors.cautionStrong
    readonly property color good: Appearance.colors.good
    readonly property color noteInk: Appearance.colors.noteInk

    readonly property string family: Appearance.family
    readonly property real widthScale: Math.min(Appearance.textScale, 1.4) // Panels grow with their text, but leave room for the model.
    readonly property int touch: 46 // The smallest size that a finger hits reliably
    readonly property int largeTouch: 64 // For what operators use with gloves
    readonly property int gap: 12
    readonly property int radius: 12

    // The size of text in pixels, from its usual size
    function px(usual) {
        return Math.round(usual * Appearance.textScale)
    }
}
