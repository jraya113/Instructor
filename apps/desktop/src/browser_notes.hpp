#pragma once

#include "instructor/core/project.hpp"
#include "instructor/share/browser_note.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace instructor::desktop {

/// Puts what operators send from their browsers into the shop folder, as notes like those of Operator. Can be used on
/// several threads, because it keeps what it needs of the instruction as it was when sharing began.
class BrowserNotes {
public:
    /// `feedback` as from feedback::FeedbackIn
    BrowserNotes(const core::Project& project, std::filesystem::path feedback);

    /// A share::TakeNote
    std::string operator()(const share::BrowserNote& sent) const;

private:
    struct Step {
        std::string id;
        std::string title;
    };

    /// Such as "Station 1, Left side". Empty when there is no such station.
    [[nodiscard]] std::string PlaceOf(const share::BrowserNote& sent) const;

    std::string title_;
    std::vector<Step> steps_;
    std::vector<core::Station> stations_;
    std::filesystem::path feedback_;
};

} // namespace instructor::desktop
