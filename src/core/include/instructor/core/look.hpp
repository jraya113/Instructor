#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

// How instructions look. All that show one take their colors from here: Operator, the page for browsers and the PDF.
// See docs/look.md.
namespace instructor::core {

/// Written in all colors here, such as "#1f6fe5"
using ColorCode = std::string;

inline constexpr int kLeastTextPercent = 80;
inline constexpr int kMostTextPercent = 160;

/// What the author chose for an instruction. Empty texts stand for the standard.
struct Look {
    std::string font;      // The name of a font family. A device without it shows its own font
    int textPercent = 100; // Of the usual size
    ColorCode main;        // Buttons, the current step and what else stands out
    ColorCode text;
    ColorCode panel; // Behind the text
    ColorCode page;  // Around the panels

    friend bool operator==(const Look&, const Look&) = default;
};

/// All colors of a screen. Those that nobody chooses follow from the others.
struct Colors {
    ColorCode page;
    ColorCode panel;
    ColorCode line; // Around panels
    ColorCode ink;
    ColorCode quiet; // Text that matters less
    ColorCode accent;
    ColorCode accentPressed;
    ColorCode accentInk; // Text on `accent`
    ColorCode emphasis; // Text that stands out on a panel: `accent` where that can be read
};
[[nodiscard]] Colors ColorsOf(const Look& look);

/// Paper stays white, to save ink. So colors that cannot be read on white are left out.
struct PaperColors {
    ColorCode ink;
    ColorCode title;
};
[[nodiscard]] PaperColors PaperColorsOf(const Look& look);

// Warnings mean the same in every instruction, so nobody can change their colors. Their text is always kNoteInk.
inline constexpr std::string_view kWarningColor = "#fbd5d2";
inline constexpr std::string_view kCautionColor = "#fdeebf";
inline constexpr std::string_view kWarningStrong = "#b3261e"; // For borders, and for the word "Warning" on its color
inline constexpr std::string_view kCautionStrong = "#8a5200";
inline constexpr std::string_view kGoodColor = "#d5efdc";
inline constexpr std::string_view kNoteInk = "#1c2430";

/// Whether this is "#" and six hexadecimal digits
[[nodiscard]] bool IsColorCode(std::string_view text);
/// How well one color can be read on the other: from 1, the same, to 21, black on white. As WCAG 2 defines it
[[nodiscard]] double Contrast(std::string_view one, std::string_view other);
/// Whether buttons in the main color stand out from the panels and the page
[[nodiscard]] bool AreButtonsVisible(const Look& look);
/// What is hard to read with this look, in sentences for the author. Empty when all is well.
[[nodiscard]] std::vector<std::string> ProblemsOf(const Look& look);

/// The same look without values that no program could show
[[nodiscard]] Look Cleaned(Look look);

struct ReadyLook {
    std::string_view id; // In settings. Never change one
    std::string_view name;
    std::string_view main;
    std::string_view text;
    std::string_view panel;
    std::string_view page;
};
inline constexpr std::array kReadyLooks{
    ReadyLook{"light", "Light", "", "", "", ""}, // The standard
    ReadyLook{"dark", "Dark", "#2f74d0", "#eef2f7", "#1d242e", "#10151b"},
    ReadyLook{"contrast", "High contrast", "#ffd400", "#ffffff", "#000000", "#000000"},
    ReadyLook{"green", "Green", "#1f7a43", "", "", "#eaf2ec"},
    ReadyLook{"warm", "Warm", "#a8480f", "#2b211a", "#fffdf8", "#f5eee3"},
};
/// `look` with the colors of `ready`. The font and the size stay.
[[nodiscard]] Look WithColorsOf(const ReadyLook& ready, Look look);

} // namespace instructor::core
