#include "instructor/core/sharp_edges.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <span>
#include <utility>

namespace instructor::core {

namespace {

using Point = std::array<float, 3>;
using Triangle = std::array<std::uint32_t, 3>;
using Direction = std::array<double, 3>;

// Between the edges of a chamfer, which has 45 degrees, and those of a coarse round part
constexpr double kCosineOfSharp = 0.766;      // 40 degrees
constexpr double kCosineOfHalfSharp = 0.9397; // 20 degrees

double Dot(const Direction& a, const Direction& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/// With a length of 1. All zero for a direction without a length
Direction Unit(const Direction& d) {
    const double length = std::sqrt(Dot(d, d));
    return length > 0.0 ? Direction{d[0] / length, d[1] / length, d[2] / length} : Direction{};
}

/// Its length is twice the area of the triangle, so large triangles count more when normals are added.
Direction NormalOf(const std::vector<Point>& points, const Triangle& t) {
    Direction u{};
    Direction v{};
    for (std::size_t i = 0; i < 3; ++i) {
        u[i] = static_cast<double>(points[t[1]][i]) - points[t[0]][i];
        v[i] = static_cast<double>(points[t[2]][i]) - points[t[0]][i];
    }
    return {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
}

/// Which corners are at each point. Corner 3 * t + k is the corner k of the triangle t.
struct Corners {
    std::vector<std::size_t> starts; // Of each point in `all`, and the end
    std::vector<std::size_t> all;

    Corners(std::size_t points, const std::vector<Triangle>& triangles) : starts(points + 1, 0), all(3 * triangles.size()) {
        for (const auto& t : triangles) {
            for (const auto point : t) {
                ++starts[point + 1];
            }
        }
        std::partial_sum(starts.begin(), starts.end(), starts.begin());
        auto next = starts;
        for (std::size_t corner = 0; corner < all.size(); ++corner) {
            all[next[triangles[corner / 3][corner % 3]]++] = corner;
        }
    }

    [[nodiscard]] std::span<const std::size_t> At(std::size_t point) const {
        return std::span(all).subspan(starts[point], starts[point + 1] - starts[point]);
    }
};

/// The sum of these normals, of those that differ less than a sharp edge from `side`
Direction SumBeside(const Direction& side, std::span<const std::size_t> corners, const std::vector<Direction>& normals, const std::vector<Direction>& units) {
    Direction sum{};
    for (const auto corner : corners) {
        if (Dot(units[corner / 3], side) >= kCosineOfSharp) {
            for (std::size_t i = 0; i < 3; ++i) {
                sum[i] += normals[corner / 3][i];
            }
        }
    }
    return Unit(sum);
}

/// For each point, the first of those in the same place
std::vector<std::uint32_t> Joined(const std::vector<Point>& points) {
    std::vector<std::uint32_t> order(points.size());
    std::iota(order.begin(), order.end(), 0U);
    std::ranges::sort(order, [&points](auto a, auto b) { return std::pair(points[a], a) < std::pair(points[b], b); });
    std::vector<std::uint32_t> first(points.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        const bool isSame = i > 0 && points[order[i]] == points[order[i - 1]];
        first[order[i]] = isSame ? first[order[i - 1]] : order[i];
    }
    return first;
}

} // namespace

void SplitAtSharpEdges(std::vector<Point>& points, std::vector<Point>& normals, std::vector<Triangle>& triangles) {
    std::vector<Direction> all;
    std::ranges::transform(triangles, std::back_inserter(all), [&points](const auto& t) { return NormalOf(points, t); });
    std::vector<Direction> units;
    std::ranges::transform(all, std::back_inserter(units), Unit);
    const std::size_t count = points.size();
    const Corners corners(count, triangles);
    std::vector<std::pair<Point, std::uint32_t>> made; // The normals at one point, and the point that has each of them
    for (std::size_t point = 0; point < count; ++point) {
        const auto here = corners.At(point);
        const Direction middle{normals[point][0], normals[point][1], normals[point][2]};
        // This is the case almost everywhere, and fast where very many triangles meet.
        if (std::ranges::all_of(here, [&](auto corner) { return Dot(units[corner / 3], middle) >= kCosineOfHalfSharp; })) {
            continue;
        }
        made.clear();
        for (const auto corner : here) {
            const auto& side = units[corner / 3];
            if (Dot(side, side) == 0.0) {
                continue; // A triangle without an area cannot be seen.
            }
            const auto sum = SumBeside(side, here, all, units);
            const Point normal{static_cast<float>(sum[0]), static_cast<float>(sum[1]), static_cast<float>(sum[2])};
            auto same = std::ranges::find(made, normal, &std::pair<Point, std::uint32_t>::first);
            if (same == made.end()) {
                const bool isFirst = made.empty(); // It keeps the point that is there.
                const auto place = isFirst ? point : points.size();
                if (isFirst) {
                    normals[point] = normal;
                } else {
                    points.push_back(Point(points[point]));
                    normals.push_back(normal);
                }
                same = made.insert(made.end(), {normal, static_cast<std::uint32_t>(place)});
            }
            triangles[corner / 3][corner % 3] = same->second;
        }
    }
}

SharpEdges SharpEdgesOf(const std::vector<Point>& points, const std::vector<Point>& normals, const std::vector<Triangle>& triangles) {
    struct Side {
        std::pair<std::uint32_t, std::uint32_t> ends;
        std::pair<std::uint32_t, std::uint32_t> own; // The points that this triangle has there
        std::size_t triangle;
    };
    const auto joined = Joined(points);
    std::vector<Direction> units;
    std::vector<Side> sides;
    sides.reserve(3 * triangles.size());
    for (const auto& t : triangles) {
        const auto normal = Unit(NormalOf(points, t));
        if (Dot(normal, normal) == 0.0) {
            continue; // Without an area, it bounds nothing.
        }
        for (std::size_t k = 0; k < 3; ++k) {
            std::pair own(t[k], t[(k + 1) % 3]);
            if (joined[own.first] > joined[own.second]) {
                std::swap(own.first, own.second);
            }
            sides.push_back({{joined[own.first], joined[own.second]}, own, units.size()});
        }
        units.push_back(normal);
    }
    std::ranges::sort(sides, {}, &Side::ends);
    const auto differ = [&normals](std::uint32_t a, std::uint32_t b) {
        const auto direction = [&normals](std::uint32_t point) { return Direction{normals[point][0], normals[point][1], normals[point][2]}; };
        return a != b && Dot(direction(a), direction(b)) < kCosineOfHalfSharp;
    };
    SharpEdges edges;
    for (auto from = sides.begin(); from != sides.end();) {
        const auto to = std::find_if(from, sides.end(), [&from](const Side& side) { return side.ends != from->ends; });
        const auto turns = [&](const Side& side) {
            return Dot(units[side.triangle], units[from->triangle]) < kCosineOfSharp &&
                   (normals.empty() || differ(side.own.first, from->own.first) || differ(side.own.second, from->own.second));
        };
        const bool isAlone = to - from == 1;
        edges.isClosed = edges.isClosed && !isAlone;
        if (isAlone || std::any_of(from + 1, to, turns)) {
            edges.lines.push_back(from->ends);
        }
        from = to;
    }
    return edges;
}

} // namespace instructor::core
