#pragma once

#include "instructor/checklists/calendar.hpp"
#include "instructor/core/result.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace instructor::checklists {

/// A gage, a torque wrench or another tool that is calibrated from time to time
struct Gage {
    std::string id; // What is written on it, such as "CAL-14"
    std::string name;
    Day due{};           // The last day on which it may be used
    bool inUse = true; // False for one that is broken, lost or away

    friend bool operator==(const Gage&, const Gage&) = default;
};

enum class GageState { Ready, DueSoon, Overdue, OutOfUse, Unknown };

enum class ListState {
    None,    // The shop keeps no list, so nobody judges its gages
    Read,
    Missing, // There should be one, but it cannot be read. Then no gage counts as good
};

/// The shop's own list
struct GageList {
    ListState state = ListState::None;
    std::vector<Gage> gages;
    Day changed{}; // When the list was last saved. A device whose clock is before that cannot judge dates
    int warnDays = 7;
    bool hasOtherColumns = false; // The file says more than this about the gages, and writing the list would lose it

    /// Capital and small letters are the same. Null when the list does not have it.
    [[nodiscard]] const Gage* Find(std::string_view id) const;
    [[nodiscard]] GageState StateOf(std::string_view id, Day today) const;
    [[nodiscard]] bool CanJudge(Day today) const { return !changed.ok() || today >= changed; }
};

/// Reads the CSV file of the shop: `id,name,due,status`, in any order of columns. The status is "in use" or "out of
/// use", and an empty one is "in use". A row that is wrong makes the whole list fail and names the row, because a
/// gage that is missing without a word is worse.
[[nodiscard]] core::Result<GageList> GagesFromCsv(std::string_view csv);
[[nodiscard]] std::string ToCsv(const GageList& list);

} // namespace instructor::checklists
