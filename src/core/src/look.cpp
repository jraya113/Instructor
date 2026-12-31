#include "instructor/core/look.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <utility>

namespace instructor::core {

namespace {

constexpr std::string_view kWhite = "#ffffff";
constexpr std::string_view kBlack = "#000000";
// The standard look. The style of the browser viewer has the same values.
constexpr std::string_view kPage = "#eef1f5";
constexpr std::string_view kPanel = "#ffffff";
constexpr std::string_view kLine = "#d5dbe3";
constexpr std::string_view kQuiet = "#5a6573";
constexpr std::string_view kAccent = "#1f6fe5";
constexpr std::string_view kAccentPressed = "#1a5fc4";

// The least contrast that WCAG 2 asks for
constexpr double kForText = 4.5;
constexpr double kForLargeText = 3.0; // And for buttons
// White text on buttons is large, and people are used to it. So it stays until this contrast.
constexpr double kForWhiteOnButtons = 4.0;

using Rgb = std::array<int, 3>;

Rgb RgbOf(std::string_view color) {
    Rgb rgb{};
    if (IsColorCode(color)) {
        for (std::size_t i = 0; i < rgb.size(); ++i) {
            const char* digits = color.data() + 1 + 2 * i;
            std::from_chars(digits, digits + 2, rgb[i], 16);
        }
    }
    return rgb;
}

/// `share` of the way from one color to the other
ColorCode Mix(std::string_view from, std::string_view to, double share) {
    constexpr std::string_view kDigits = "0123456789abcdef";
    const Rgb a = RgbOf(from);
    const Rgb b = RgbOf(to);
    ColorCode mixed = "#";
    for (std::size_t i = 0; i < a.size(); ++i) {
        const auto value = static_cast<std::size_t>(std::lround(a[i] + (b[i] - a[i]) * share));
        mixed += kDigits[value / 16];
        mixed += kDigits[value % 16];
    }
    return mixed;
}

/// How bright a color looks, from 0 to 1. As WCAG 2 defines it
double Luminance(std::string_view color) {
    const auto linear = [](int value) {
        const double share = value / 255.0;
        return share <= 0.04045 ? share / 12.92 : std::pow((share + 0.055) / 1.055, 2.4);
    };
    const Rgb rgb = RgbOf(color);
    return 0.2126 * linear(rgb[0]) + 0.7152 * linear(rgb[1]) + 0.0722 * linear(rgb[2]);
}

ColorCode Or(const ColorCode& chosen, std::string_view standard) {
    return ColorCode(chosen.empty() ? standard : std::string_view(chosen));
}

} // namespace

bool IsColorCode(std::string_view text) {
    return text.size() == 7 && text.front() == '#' && text.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string_view::npos;
}

double Contrast(std::string_view one, std::string_view other) {
    const auto [dark, bright] = std::minmax({Luminance(one), Luminance(other)});
    return (bright + 0.05) / (dark + 0.05);
}

Look Cleaned(Look look) {
    for (auto* color : {&look.main, &look.text, &look.panel, &look.page}) {
        if (!IsColorCode(*color)) {
            color->clear();
        }
    }
    look.textPercent = std::clamp(look.textPercent, kLeastTextPercent, kMostTextPercent);
    return look;
}

Colors ColorsOf(const Look& look) {
    const Look clean = Cleaned(look);
    Colors colors;
    colors.page = Or(clean.page, kPage);
    colors.panel = Or(clean.panel, kPanel);
    colors.ink = Or(clean.text, kNoteInk);
    const bool isUsual = clean.panel.empty() && clean.text.empty();
    colors.line = isUsual ? ColorCode(kLine) : Mix(colors.panel, colors.ink, 0.25);
    colors.quiet = isUsual ? ColorCode(kQuiet) : Mix(colors.ink, colors.panel, 0.25);
    colors.accent = Or(clean.main, kAccent);
    colors.accentPressed = clean.main.empty() ? ColorCode(kAccentPressed) : Mix(colors.accent, kBlack, 0.15);
    colors.accentInk = ColorCode(Contrast(kWhite, colors.accent) >= kForWhiteOnButtons ? kWhite : kBlack);
    colors.emphasis = Contrast(colors.accent, colors.panel) >= kForLargeText ? colors.accent : colors.ink;
    return colors;
}

PaperColors PaperColorsOf(const Look& look) {
    const Look clean = Cleaned(look);
    PaperColors colors;
    colors.ink = !clean.text.empty() && Contrast(clean.text, kWhite) >= kForText ? clean.text : ColorCode(kNoteInk);
    colors.title = !clean.main.empty() && Contrast(clean.main, kWhite) >= kForLargeText ? clean.main : colors.ink;
    return colors;
}

bool AreButtonsVisible(const Look& look) {
    const Colors colors = ColorsOf(look);
    return std::min(Contrast(colors.accent, colors.panel), Contrast(colors.accent, colors.page)) >= kForLargeText;
}

std::vector<std::string> ProblemsOf(const Look& look) {
    const Colors colors = ColorsOf(look);
    std::vector<std::string> problems;
    if (Contrast(colors.ink, colors.panel) < kForText) {
        problems.emplace_back("The text is hard to read on the panels.");
    }
    if (Contrast(colors.ink, colors.page) < kForText) {
        problems.emplace_back("The text is hard to read on the background."); // Notes and checks have that color.
    }
    if (!AreButtonsVisible(look)) {
        problems.emplace_back("The buttons are hard to see. Choose a main color that differs more from the panels and the background.");
    }
    return problems;
}

Look WithColorsOf(const ReadyLook& ready, Look look) {
    look.main = ready.main;
    look.text = ready.text;
    look.panel = ready.panel;
    look.page = ready.page;
    return look;
}

} // namespace instructor::core
