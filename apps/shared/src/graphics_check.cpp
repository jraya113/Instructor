#include "graphics_check.hpp"

#include <QCoreApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>

#include <utility>

namespace instructor::shared {

bool CanDraw3D() {
    constexpr std::pair kNeeded{3, 2};
    QOffscreenSurface surface;
    surface.create();
    QOpenGLContext context;
    return context.create() && context.makeCurrent(&surface) && context.format().version() >= kNeeded;
}

QString No3DText() {
    return QCoreApplication::translate("Graphics", "This computer cannot show 3D models. The program needs OpenGL 3.2 or newer. "
                                                   "Install the newest driver for the graphics card. Over a remote connection, "
                                                   "start the program on the computer itself.");
}

} // namespace instructor::shared
