#include "app_look.hpp"

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QPalette>
#include <QSettings>

#include <algorithm>
#include <cmath>

namespace instructor::desktop {

namespace {

constexpr auto kScheme = "look/scheme";
constexpr auto kMain = "look/mainColor";
constexpr auto kFont = "look/font";
constexpr auto kPoints = "look/points";

/// The font from before any choice
const QFont& SystemFont() {
    static const QFont font = QApplication::font();
    return font;
}

QColor ColorOf(const core::ColorCode& code) {
    return QColor(QString::fromStdString(code));
}

/// `share` of the way from one color to the other
QColor Between(const QColor& from, const QColor& to, float share) {
    const auto mix = [share](float a, float b) { return a + (b - a) * share; };
    return QColor::fromRgbF(mix(from.redF(), to.redF()), mix(from.greenF(), to.greenF()), mix(from.blueF(), to.blueF()));
}

void SetMain(QPalette& palette, const core::Colors& colors) {
    palette.setColor(QPalette::Highlight, ColorOf(colors.accent));
    palette.setColor(QPalette::Accent, ColorOf(colors.accent));
    palette.setColor(QPalette::HighlightedText, ColorOf(colors.accentInk));
}

QPalette PaletteOf(const core::Colors& colors) {
    const QColor ink = ColorOf(colors.ink);
    const QColor panel = ColorOf(colors.panel);
    // The style draws the edges of fields in a dark color, so on black only another background shows where they are.
    const QColor page = colors.page == colors.panel ? Between(panel, ink, 0.12F) : ColorOf(colors.page);
    QPalette palette(Between(page, ink, 0.1F), page); // Also gives the shades of the edges
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText}) {
        palette.setColor(role, ink);
        palette.setColor(QPalette::Disabled, role, Between(ink, page, 0.55F));
    }
    palette.setColor(QPalette::Base, panel);
    palette.setColor(QPalette::AlternateBase, Between(panel, ink, 0.05F));
    palette.setColor(QPalette::ToolTipBase, panel);
    palette.setColor(QPalette::PlaceholderText, ColorOf(colors.quiet));
    palette.setColor(QPalette::Link, ColorOf(colors.emphasis));
    SetMain(palette, colors);
    return palette;
}

/// Windows has other colors for the window in front than for the others, also for these two. Headings in a list would change
/// their color with that. And the chosen step would hardly be seen while the author works in another list.
void ShowListsTheSameEverywhere(QPalette& palette) {
    const QColor base = palette.color(QPalette::Active, QPalette::Base);
    const QColor text = palette.color(QPalette::Active, QPalette::Text);
    palette.setColor(QPalette::AlternateBase, Between(base, text, 0.08F));
    palette.setColor(QPalette::Inactive, QPalette::Highlight, Between(base, palette.color(QPalette::Active, QPalette::Highlight), 0.4F));
    palette.setColor(QPalette::Inactive, QPalette::HighlightedText, text);
}

/// When Windows is dark, Qt fills check boxes with the main color, ticked or not. Here only the tick makes the difference.
/// The style hardly draws an edge around them, so their color differs a little from the window.
void ShowEmptyBoxesEmpty() {
    QPalette palette = QApplication::palette();
    palette.setColor(QPalette::Base, Between(palette.color(QPalette::Base), palette.color(QPalette::Text), 0.2F));
    QApplication::setPalette(palette, "QCheckBox");
}

} // namespace

int SystemPoints() {
    const int points = static_cast<int>(std::lround(SystemFont().pointSizeF()));
    return points > 0 ? std::clamp(points, kLeastPoints, kMostPoints) : 9; // A font in pixels has no points.
}

AppLook LoadAppLook() {
    const QSettings settings;
    AppLook look{settings.value(kScheme).toString(), settings.value(kMain).toString().toStdString(), settings.value(kFont).toString(),
                 settings.value(kPoints).toInt()};
    if (!core::IsColorCode(look.main)) {
        look.main.clear();
    }
    if (look.points != 0) {
        look.points = std::clamp(look.points, kLeastPoints, kMostPoints);
    }
    return look;
}

void SaveAppLook(const AppLook& look) {
    QSettings settings;
    settings.setValue(kScheme, look.scheme);
    settings.setValue(kMain, QString::fromStdString(look.main));
    settings.setValue(kFont, look.font);
    settings.setValue(kPoints, look.points);
}

void Apply(const AppLook& look) {
    QFont font = SystemFont(); // Before the first change
    if (!look.font.isEmpty()) {
        font.setFamily(look.font);
    }
    if (look.points > 0) {
        font.setPointSize(look.points);
    }
    QApplication::setFont(font);

    const auto ready = std::ranges::find(core::kReadyLooks, look.scheme.toStdString(), &core::ReadyLook::id);
    core::Look colors;
    if (ready != core::kReadyLooks.end()) {
        colors = WithColorsOf(*ready, colors);
    }
    if (!look.main.empty()) {
        colors.main = look.main;
    }
    QPalette palette; // Without a scheme, what is not set here follows the system.
    if (ready != core::kReadyLooks.end()) {
        palette = PaletteOf(core::ColorsOf(colors));
    } else if (!look.main.empty()) {
        SetMain(palette, core::ColorsOf(colors));
    }
    ShowListsTheSameEverywhere(palette);
    QApplication::setPalette(palette);
    ShowEmptyBoxesEmpty();
}

} // namespace instructor::desktop
