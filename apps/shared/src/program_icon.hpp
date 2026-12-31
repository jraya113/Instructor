#pragma once

#include <QIcon>
#include <QString>

namespace instructor::shared {

/// The icon of a program in all sizes: "author", "operator", or "instructor" for both together. Empty for other names.
QIcon ProgramIcon(const QString& name);

} // namespace instructor::shared
