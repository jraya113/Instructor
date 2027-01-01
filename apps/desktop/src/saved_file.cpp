#include "saved_file.hpp"

#include "instructor/core/model_link.hpp"

#include <filesystem>

namespace instructor::desktop {

namespace {

std::filesystem::path PathFrom(const QString& path) {
    return path.toStdU16String();
}

} // namespace

bool SavedFile::IsReadOnly() const {
    return !path_.isEmpty() && core::IsReadOnly(PathFrom(path_));
}

void SavedFile::Set(const QString& path) {
    path_ = path;
    state_ = path_.isEmpty() ? std::nullopt : core::StateOf(PathFrom(path_));
    const auto mark = state_ ? core::MarkOf(PathFrom(path_)) : std::nullopt;
    mark_ = mark ? mark->content : std::string();
}

void SavedFile::Set(const QString& path, const std::string& mark) {
    path_ = path;
    state_.reset(); // So that the first look at the file compares what is in it.
    mark_ = mark;
}

void SavedFile::WasReadAt(const std::optional<core::FileState>& state) {
    if (!path_.isEmpty() && state_ != state) {
        state_ = state;
        mark_.clear();
    }
}

QString SavedFile::Save(const core::Project& project, const QString& path) {
    const auto saved = core::SaveProject(project, PathFrom(path));
    if (!saved) {
        return QString::fromStdString(saved.error);
    }
    Set(path);
    return {};
}

SavedFile::Look SavedFile::LookAgain() {
    const auto now = path_.isEmpty() ? std::nullopt : core::StateOf(PathFrom(path_));
    if (!now || now == state_) { // Saving simply makes a file again that is gone.
        return {};
    }
    auto mark = core::MarkOf(PathFrom(path_));
    if (!mark || mark->content != mark_) {
        return {true};
    }
    // A vault corrected the path to the model, because one of the two files has another name or folder now.
    state_ = now;
    return {false, std::move(mark->source)};
}

} // namespace instructor::desktop
