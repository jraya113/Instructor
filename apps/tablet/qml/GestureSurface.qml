import QtQuick

// The gestures on the 3D model: one finger turns it, and two move and zoom.
Item {
    id: surface
    required property ModelItem view

    DragHandler {
        id: turning
        target: null
        minimumPointCount: 1
        maximumPointCount: 1
        property point last
        onActiveChanged: last = Qt.point(0, 0)
        onActiveTranslationChanged: {
            if (active) {
                surface.view.turn(activeTranslation.x - last.x, activeTranslation.y - last.y)
                last = Qt.point(activeTranslation.x, activeTranslation.y)
            }
        }
    }
    PinchHandler {
        target: null
        property point last
        onActiveChanged: last = Qt.point(0, 0)
        onTranslationChanged: {
            if (active) {
                surface.view.move(activeTranslation.x - last.x, activeTranslation.y - last.y)
                last = Qt.point(activeTranslation.x, activeTranslation.y)
            }
        }
        onScaleChanged: (delta) => surface.view.zoom(delta)
    }
    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: (event) => surface.view.zoom(Math.pow(1.0015, event.angleDelta.y))
    }
    TapHandler {
        onDoubleTapped: surface.view.fit()
    }
}
