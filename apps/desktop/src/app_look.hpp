#pragma once

#include "instructor/core/look.hpp"

#include <QString>

namespace instructor::desktop {

/// How Author itself looks on this computer. It has nothing to do with the look of an instruction.
struct AppLook {
    QString scheme;      // The ID of a core::ReadyLook. Empty to follow the system
    core::ColorCode main; // Empty for that of the scheme
    QString font;        // Empty for that of the system, like the size
    int points = 0;

    friend bool operator==(const AppLook&, const AppLook&) = default;
};

inline constexpr int kLeastPoints = 8;
inline constexpr int kMostPoints = 20;

[[nodiscard]] AppLook LoadAppLook();
void SaveAppLook(const AppLook& look);
/// Changes all windows of the app at once.
void Apply(const AppLook& look);
/// The size of the system's font, in points
[[nodiscard]] int SystemPoints();

} // namespace instructor::desktop
