#pragma once

#include "instructor/core/project.hpp"
#include "instructor/feedback/feedback.hpp"
#include "instructor/share/browser_note.hpp"

#include <chrono>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace instructor::desktop {

/// Puts what operators send from their browsers into the shop folder, as notes like those of Operator, and finds the
/// answers there. Can be used on several threads, because it keeps what it needs of the instruction as it was when sharing began.
class BrowserNotes {
public:
    /// `feedback` as from feedback::FeedbackIn
    BrowserNotes(const core::Project& project, std::filesystem::path feedback);

    // As in share::NoteKeeper
    [[nodiscard]] core::Result<std::string> Take(const share::BrowserNote& sent);
    [[nodiscard]] std::vector<share::NoteState> Find(const std::vector<std::string>& ids);

private:
    struct Step {
        std::string id;
        std::string title;
    };

    /// Such as "Station 1, Left side". Empty when there is no such station.
    [[nodiscard]] std::string PlaceOf(const share::BrowserNote& sent) const;

    std::string title_;
    std::string model_; // Its name. Notes from before somebody chose a title have it.
    std::vector<Step> steps_;
    std::vector<core::Station> stations_;
    std::filesystem::path feedback_;

    /// Reads the shop folder when that is some time ago. While one thread reads, the others go on with what is known, so
    /// that a slow network does not hold up the instruction itself.
    void ReadAgain();
    std::mutex mutex_; // For the three below
    std::vector<feedback::Message> known_;
    std::chrono::steady_clock::time_point next_; // When to read again
    bool isReading_ = false;
};

/// Keeps the notes about the project as it is now.
[[nodiscard]] share::NoteKeeper KeeperOf(const core::Project& project, const std::filesystem::path& feedback);

} // namespace instructor::desktop
