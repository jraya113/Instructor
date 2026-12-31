#pragma once

#include <QString>

// What the parts of the main window share about files
namespace instructor::desktop {

inline constexpr auto kFolderSetting = "lastFolder";

/// The files that hold a model, for a file dialog, such as "*.step *.stp"
[[nodiscard]] QString ModelPatterns();

/// The text without what file names forbid
[[nodiscard]] QString FileName(QString text);

} // namespace instructor::desktop
