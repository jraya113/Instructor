#pragma once

#include "instructor/core/model.hpp"

#include <optional>
#include <vector>

namespace instructor::flexible {

/// A rotation, as a quaternion of length 1
struct Rotation {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 1.0;
};

/// The line that a flexible part follows, in one shape. Each point has a frame: its x runs along the line, and y
/// and z lie across it. For a closed line, the last point is at the same place as the first.
struct Line {
    std::vector<core::Vec3> points;
    std::vector<Rotation> frames;
};

struct FrameOptions {
    /// For a sheet: the direction that stays straight. The frames have it as their y.
    std::optional<core::Vec3> across{};
    core::Vec3 up{0.0, 0.0, 1.0}; // Close to the z of the first frame, when there is no `across`
    bool closed = false;
};

/// What stays in place while a part goes from one shape to another
struct Hold {
    double at = 0.0;       // This place goes the straight way: 0 is the start of the line, and 1 its end
    bool bothEnds = false; // The ends go the straight way too. Needed for a closed line
};

/// A smooth curve through these points. With `closed`, it goes on to the first one again.
[[nodiscard]] std::vector<core::Vec3> Smooth(const std::vector<core::Vec3>& points, bool closed = false);

[[nodiscard]] double LengthOf(const std::vector<core::Vec3>& points);

/// `pieces` + 1 points at equal distances along the line, `length` in all. A line that is too short goes on straight,
/// and of one that is too long the rest is left out. So a part keeps its length in every shape. Empty when there are
/// no two different points, or `length` or `pieces` is not above 0.
[[nodiscard]] std::vector<core::Vec3> Evenly(const std::vector<core::Vec3>& points, int pieces, double length);

/// Gives each point its frame. Without `across`, they turn as little as possible, so that a cable is not twisted.
[[nodiscard]] Line WithFrames(std::vector<core::Vec3> points, const FrameOptions& options = {});

/// The shape between two others that have the same number of points, for `progress` from 0 to 1. It mixes the bends
/// and not the places, so the length stays, and a sheet around a pipe unrolls instead of shrinking.
[[nodiscard]] Line Between(const Line& from, const Line& to, double progress, const Hold& hold = {});

/// The radius of the tightest bend, for points at equal distances. Infinite for a straight line. It can be off by 10%
/// when the line comes from a mesh with corners, so do not call a bend too tight for less.
[[nodiscard]] double TightestBend(const std::vector<core::Vec3>& points);

} // namespace instructor::flexible
