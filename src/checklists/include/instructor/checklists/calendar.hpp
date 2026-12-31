#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace instructor::checklists {

using Day = std::chrono::year_month_day;

/// A point in time, with the difference between local time and UTC at the place of the device
struct Moment {
    std::chrono::sys_seconds utc{};
    std::chrono::minutes offset{0};

    /// The local date
    [[nodiscard]] Day Today() const;

    friend bool operator==(const Moment&, const Moment&) = default;
};

/// "2027-04-30"
[[nodiscard]] std::string ToText(Day day);
/// Also reads "4/30/2027", which is what Excel makes of it in the USA. The month always comes first there.
[[nodiscard]] std::optional<Day> DayFrom(std::string_view text);

/// "2026-12-31T02:21:05-05:00", in local time
[[nodiscard]] std::string ToText(const Moment& moment);
[[nodiscard]] std::optional<Moment> MomentFrom(std::string_view text);

} // namespace instructor::checklists
