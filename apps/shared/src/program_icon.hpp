#pragma once

#include <QIcon>
#include <QPixmap>
#include <QString>

namespace instructor::shared {

/// The icon of a program in all sizes: "author", "operator", or "instructor" for both together. Empty for other names.
QIcon ProgramIcon(const QString& name);

/// The name Spark Assembler as it is lettered in the whole family of programs, in gold on blue. `scale` is the one of
/// the screen, so the picture has height * scale rows. Keeps its colors in a dark window.
QPixmap ProgramLogo(int height, qreal scale);

} // namespace instructor::shared
