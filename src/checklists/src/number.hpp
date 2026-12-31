#pragma once

#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace instructor::checklists {

/// Reads a number as people type it, with a point or a comma before the decimals. "1,234.5" and "1,234"
/// are not clear, because the comma can also stand between thousands, so they are none. "0,125" is clear. The language of the system plays no part.
[[nodiscard]] inline std::optional<double> NumberFrom(std::string_view typed) {
    const auto first = typed.find_first_not_of(' ');
    if (first == std::string_view::npos) {
        return std::nullopt;
    }
    std::string text(typed.substr(first, typed.find_last_not_of(' ') - first + 1));
    if (text.starts_with('+') && !text.starts_with("+-")) {
        text.erase(0, 1);
    }
    if (const auto comma = text.find(','); comma != std::string::npos) {
        const bool startsWithZero = text.starts_with('0') || text.starts_with("-0");
        if (text.size() - comma == 4 && !startsWithZero) {
            return std::nullopt;
        }
        text[comma] = '.';
    }
    double number = 0.0;
    const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), number, std::chars_format::fixed);
    const bool isWhole = problem == std::errc() && end == text.data() + text.size();
    return isWhole && std::isfinite(number) ? std::optional(number) : std::nullopt;
}

/// The shortest text that gives the same number again, such as "19.8"
[[nodiscard]] inline std::string NumberText(double number) {
    char text[32];
    return {text, std::to_chars(text, text + sizeof text, number).ptr};
}

} // namespace instructor::checklists
