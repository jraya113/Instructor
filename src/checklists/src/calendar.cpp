#include "instructor/checklists/calendar.hpp"

#include <array>
#include <charconv>
#include <cstdio>

namespace instructor::checklists {

namespace {

using namespace std::chrono;

/// Takes a number of `least` to `most` digits from the front.
std::optional<int> TakeNumber(std::string_view& text, std::size_t least, std::size_t most) {
    std::size_t digits = 0;
    while (digits < text.size() && digits < most && text[digits] >= '0' && text[digits] <= '9') {
        ++digits;
    }
    if (digits < least) {
        return std::nullopt;
    }
    int number = 0;
    std::from_chars(text.data(), text.data() + digits, number);
    text.remove_prefix(digits);
    return number;
}

bool Take(std::string_view& text, char wanted) {
    if (!text.starts_with(wanted)) {
        return false;
    }
    text.remove_prefix(1);
    return true;
}

std::optional<Day> RealDay(int y, int m, int d) {
    const Day date{year{y}, month{static_cast<unsigned>(m)}, day{static_cast<unsigned>(d)}};
    return date.ok() ? std::optional(date) : std::nullopt;
}

std::optional<Day> TakeIsoDay(std::string_view& text) {
    const auto y = TakeNumber(text, 4, 4);
    const auto m = y && Take(text, '-') ? TakeNumber(text, 2, 2) : std::nullopt;
    const auto d = m && Take(text, '-') ? TakeNumber(text, 2, 2) : std::nullopt;
    return d ? RealDay(*y, *m, *d) : std::nullopt;
}

} // namespace

Day Moment::Today() const { return Day{floor<days>(utc + offset)}; }

std::string ToText(Day day) {
    std::array<char, 40> text{};
    std::snprintf(text.data(), text.size(), "%04d-%02u-%02u", static_cast<int>(day.year()), static_cast<unsigned>(day.month()),
                  static_cast<unsigned>(day.day()));
    return text.data();
}

std::optional<Day> DayFrom(std::string_view text) {
    if (auto rest = text; const auto day = TakeIsoDay(rest)) {
        return rest.empty() ? day : std::nullopt;
    }
    const auto m = TakeNumber(text, 1, 2);
    const auto d = m && Take(text, '/') ? TakeNumber(text, 1, 2) : std::nullopt;
    const auto y = d && Take(text, '/') ? TakeNumber(text, 4, 4) : std::nullopt;
    return y && text.empty() ? RealDay(*y, *m, *d) : std::nullopt;
}

std::string ToText(const Moment& moment) {
    const auto local = moment.utc + moment.offset;
    const hh_mm_ss time{local - floor<days>(local)};
    const auto offset = abs(moment.offset).count();
    std::array<char, 40> text{};
    std::snprintf(text.data(), text.size(), "T%02d:%02d:%02d%c%02d:%02d", static_cast<int>(time.hours().count()), static_cast<int>(time.minutes().count()),
                  static_cast<int>(time.seconds().count()), moment.offset < minutes{0} ? '-' : '+', static_cast<int>(offset / 60), static_cast<int>(offset % 60));
    return ToText(moment.Today()) + text.data();
}

std::optional<Moment> MomentFrom(std::string_view text) {
    const auto day = TakeIsoDay(text);
    const auto h = day && Take(text, 'T') ? TakeNumber(text, 2, 2) : std::nullopt;
    const auto m = h && Take(text, ':') ? TakeNumber(text, 2, 2) : std::nullopt;
    const auto s = m && Take(text, ':') ? TakeNumber(text, 2, 2) : std::nullopt;
    if (!s || *h > 23 || *m > 59 || *s > 59) {
        return std::nullopt;
    }
    const bool isBehind = Take(text, '-');
    if (!isBehind && !Take(text, '+')) {
        return std::nullopt;
    }
    const auto offsetHours = TakeNumber(text, 2, 2);
    const auto offsetMinutes = offsetHours && Take(text, ':') ? TakeNumber(text, 2, 2) : std::nullopt;
    if (!offsetMinutes || !text.empty()) {
        return std::nullopt;
    }
    const auto offset = (hours{*offsetHours} + minutes{*offsetMinutes}) * (isBehind ? -1 : 1);
    return Moment{sys_days{*day} + hours{*h} + minutes{*m} + seconds{*s} - offset, offset};
}

} // namespace instructor::checklists
