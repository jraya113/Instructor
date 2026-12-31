#pragma once

#include <QString>

namespace instructor::shared {

/// Tells whether this computer can draw with OpenGL as VTK needs it. VTK itself would end the program.
/// Call it once there is a QGuiApplication, and after VTK's surface format was set as the default.
[[nodiscard]] bool CanDraw3D();

/// What to tell the user when it cannot
[[nodiscard]] QString No3DText();

} // namespace instructor::shared
