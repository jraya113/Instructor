import QtQuick

// The name Spark Assembler as it is lettered in the whole family of programs. Keeps its colors in every look.
Image {
    height: 104
    width: implicitHeight > 0 ? Math.round(height * implicitWidth / implicitHeight) : 0
    sourceSize.height: 2 * height // Sharp on fine screens too
    source: "qrc:/icons/logo.svg"
    Accessible.role: Accessible.Graphic
    Accessible.name: "Spark Assembler"
}
