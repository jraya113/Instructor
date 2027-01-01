#pragma once

#include "instructor/core/model.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/project_file.hpp"

#include <QString>

#include <optional>
#include <string>

namespace instructor::desktop {

/// The file of the instruction that is open, and how the author knows it. Notices when someone else has written it since.
class SavedFile {
public:
    /// Empty for an instruction that was never saved
    [[nodiscard]] const QString& Path() const { return path_; }
    /// Of the content that the author knows, as core::MarkOf
    [[nodiscard]] const std::string& Mark() const { return mark_; }
    /// A file that is not there is not read-only. Someone else can change it at any time, for example a vault.
    [[nodiscard]] bool IsReadOnly() const;

    /// The author knows this file as it is on the disk now.
    void Set(const QString& path);
    /// The author knew it with this content, for example before a crash.
    void Set(const QString& path, const std::string& mark);
    /// The file was like this when its reading began. It may have changed since.
    void WasReadAt(const std::optional<core::FileState>& state);
    /// Writes the project there, and then knows this file. Gives what went wrong, or nothing.
    [[nodiscard]] QString Save(const core::Project& project, const QString& path);

    struct Look {
        bool hasChanged = false; ///< Someone else has written other content since. A file that is gone has not changed.
        std::optional<core::ModelSource> model{}; ///< When only this was corrected: where the model file is, as the file says now
    };
    [[nodiscard]] Look LookAgain();

private:
    QString path_;
    std::optional<core::FileState> state_; // As the author knows it
    std::string mark_;
};

} // namespace instructor::desktop
