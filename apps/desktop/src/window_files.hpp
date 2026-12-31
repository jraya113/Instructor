#pragma once

#include <QString>

// What the parts of the main window share about files
namespace instructor::desktop {

inline constexpr auto kFolderSetting = "lastFolder";

/// The text without what file names forbid
[[nodiscard]] QString FileName(QString text);

} // namespace instructor::desktop
