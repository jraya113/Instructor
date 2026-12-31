#include "instructor/flexible/ready_shapes.hpp"

#include "vectors.hpp"

#include <numbers>

namespace instructor::flexible {

namespace {

constexpr int kPointsPerTurn = 16;
constexpr double kAngle = 2.0 * std::numbers::pi / kPointsPerTurn;

/// The directions of the first frame
struct Axes {
    Vec3 along;
    Vec3 side;
    Vec3 up;
};

Axes AxesOf(const Line& line) {
    const auto& frame = line.frames.front();
    return {Turned(frame, {1, 0, 0}), Turned(frame, {0, 1, 0}), Turned(frame, {0, 0, 1})};
}

bool CanBend(const Line& line) {
    return line.points.size() > 1 && line.frames.size() == line.points.size() && LengthOf(line.points) > 0.0;
}

/// Points of a curve, one for each angle, until it is as long as the line
template <typename Curve>
std::vector<Vec3> Wound(const Line& line, const Curve& at) {
    const double length = LengthOf(line.points);
    std::vector<Vec3> points{at(0.0)};
    double done = 0.0;
    for (int i = 1; done < length; ++i) {
        points.push_back(at(i * kAngle));
        done += Length(points.back() - points[points.size() - 2]);
    }
    return points;
}

} // namespace

std::vector<Vec3> Straight(const Line& line) {
    return InPlaceUpTo(line, 0.0);
}

std::vector<Vec3> InPlaceUpTo(const Line& line, double share) {
    if (!CanBend(line)) {
        return {};
    }
    constexpr std::size_t kMostPoints = 8; // In the part that stays in place
    const std::size_t last = line.points.size() - 1;
    const auto end = static_cast<std::size_t>(std::lround(std::clamp(share, 0.0, 1.0) * static_cast<double>(last)));
    std::vector<Vec3> points{line.points.front()};
    const std::size_t count = std::min(end, kMostPoints);
    for (std::size_t i = 1; i <= count; ++i) {
        points.push_back(line.points[end * i / count]);
    }
    if (end < last) {
        const double left = LengthOf({line.points.begin() + static_cast<std::ptrdiff_t>(end), line.points.end()});
        const Vec3 onward = Turned(line.frames[end], {1, 0, 0});
        points.push_back(line.points[end] + onward * (left / 2.0)); // One in the middle, to drag it
        points.push_back(line.points[end] + onward * left);
    }
    return points;
}

std::vector<Vec3> Coiled(const Line& line, double radius, double space) {
    if (!CanBend(line) || !(radius > 0.0) || !(space > 0.0)) {
        return {};
    }
    const auto [along, side, up] = AxesOf(line);
    return Wound(line, [&](double angle) {
        return line.points.front() + along * (radius * std::sin(angle)) + side * (radius * (1.0 - std::cos(angle))) +
               up * (space * angle / (2.0 * std::numbers::pi));
    });
}

std::vector<Vec3> Rolled(const Line& line, double radius, double space) {
    if (!CanBend(line) || !(radius > 0.0) || !(space > 0.0)) {
        return {};
    }
    const auto axes = AxesOf(line);
    const Vec3 middle = line.points.front() + axes.up * radius;
    return Wound(line, [&](double angle) {
        const double out = radius + space * angle / (2.0 * std::numbers::pi);
        return middle + axes.along * (out * std::sin(angle)) - axes.up * (out * std::cos(angle));
    });
}

std::vector<Vec3> Widened(const Line& line, double by) {
    constexpr int kPoints = 16;
    auto points = Evenly(line.points, kPoints, LengthOf(line.points));
    if (points.empty()) {
        return points;
    }
    points.pop_back(); // It is the first one again.
    ScaleAroundMiddle(points, by * LengthOf(line.points) / LengthOf(Smooth(points, true))); // Few points cut the corners.
    return points;
}

void ScaleAroundMiddle(std::vector<Vec3>& points, double by) {
    Vec3 middle{};
    for (const auto& point : points) {
        middle = middle + point * (1.0 / static_cast<double>(points.size()));
    }
    for (auto& point : points) {
        point = middle + (point - middle) * by;
    }
}

} // namespace instructor::flexible
