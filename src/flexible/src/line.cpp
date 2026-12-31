#include "instructor/flexible/line.hpp"

#include "vectors.hpp"

#include <array>
#include <utility>

namespace instructor::flexible {

namespace {

constexpr int kStepsPerSpan = 24; // Of a smooth curve, from one given point to the next

/// The rotation that turns the directions x, y and z to these, which are at right angles to each other
Rotation FromAxes(const Vec3& x, const Vec3& y, const Vec3& z) {
    Rotation r;
    if (const double trace = x.x + y.y + z.z; trace > 0.0) {
        r = {y.z - z.y, z.x - x.z, x.y - y.x, 1.0 + trace};
    } else if (x.x > y.y && x.x > z.z) {
        r = {1.0 + x.x - y.y - z.z, y.x + x.y, z.x + x.z, y.z - z.y};
    } else if (y.y > z.z) {
        r = {y.x + x.y, 1.0 + y.y - x.x - z.z, z.y + y.z, z.x - x.z};
    } else {
        r = {z.x + x.z, z.y + y.z, 1.0 + z.z - x.x - y.y, x.y - y.x};
    }
    const double by = 1.0 / std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
    return {r.x * by, r.y * by, r.z * by, r.w * by};
}

/// Which way the line runs at each of its points
std::vector<Vec3> DirectionsOf(const std::vector<Vec3>& points, bool closed) {
    const std::size_t last = points.size() - 1;
    std::vector<Vec3> out;
    out.reserve(points.size());
    for (std::size_t i = 0; i <= last; ++i) {
        const bool hasBefore = i > 0 || closed;
        const bool hasAfter = i < last || closed;
        const Vec3 before = !hasBefore ? Vec3{} : i > 0 ? points[i] - points[i - 1] : points[last] - points[last - 1];
        const Vec3 after = !hasAfter ? Vec3{} : i < last ? points[i + 1] - points[i] : points[1] - points[0];
        out.push_back(Unit(Unit(before) + Unit(after)));
    }
    return out;
}

/// The first direction across the line, when only the one that is up is known
Vec3 SideOf(const Vec3& up, const Vec3& along) {
    constexpr double kAlmostAlong = 0.95;
    const Vec3 other = std::abs(along.x) < 0.9 ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
    return Unit(Cross(std::abs(Dot(Unit(up), along)) > kAlmostAlong ? other : up, along));
}

} // namespace

std::vector<Vec3> Smooth(const std::vector<Vec3>& points, bool closed) {
    if (points.size() < 3) {
        return points;
    }
    // A centripetal Catmull-Rom curve: it makes no loops where the points are close together. It needs a point before
    // the first and one after the last.
    std::vector<Vec3> p{closed ? points.back() : points[0] * 2.0 - points[1]};
    p.insert(p.end(), points.begin(), points.end());
    if (closed) {
        p.push_back(points[0]);
        p.push_back(points[1]);
    } else {
        p.push_back(points.back() * 2.0 - points[points.size() - 2]);
    }
    std::vector<Vec3> out;
    for (std::size_t i = 1; i + 2 < p.size(); ++i) {
        std::array<double, 4> t{};
        for (std::size_t k = 0; k < 3; ++k) {
            t[k + 1] = t[k] + std::sqrt(Length(p[i + k] - p[i + k - 1])) + 1e-9;
        }
        for (int step = 0; step < kStepsPerSpan; ++step) {
            const double u = t[1] + (t[2] - t[1]) * step / kStepsPerSpan;
            const auto at = [u](const Vec3& a, const Vec3& b, double from, double to) { return Mix(a, b, (u - from) / (to - from)); };
            const Vec3 a = at(p[i - 1], p[i], t[0], t[1]);
            const Vec3 b = at(p[i], p[i + 1], t[1], t[2]);
            const Vec3 c = at(p[i + 1], p[i + 2], t[2], t[3]);
            out.push_back(at(at(a, b, t[0], t[2]), at(b, c, t[1], t[3]), t[1], t[2]));
        }
    }
    out.push_back(closed ? points.front() : points.back());
    return out;
}

double LengthOf(const std::vector<Vec3>& points) {
    double length = 0.0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        length += Length(points[i] - points[i - 1]);
    }
    return length;
}

std::vector<Vec3> Evenly(const std::vector<Vec3>& points, int pieces, double length) {
    std::vector<Vec3> way;
    for (const auto& point : points) {
        if (way.empty() || Length(point - way.back()) > 1e-9) {
            way.push_back(point);
        }
    }
    if (way.size() < 2 || pieces < 1 || !(length > 0.0)) {
        return {};
    }
    const double step = length / pieces;
    const Vec3 onward = Unit(way.back() - way[way.size() - 2]);
    std::vector<Vec3> out{way[0]};
    Vec3 from = way[0];
    double left = step; // Until the next point
    for (std::size_t next = 1; out.size() <= static_cast<std::size_t>(pieces);) {
        const bool isPast = next == way.size();
        const Vec3 ahead = isPast ? onward * step : way[next] - from;
        if (const double size = Length(ahead); !isPast && size < left) {
            left -= size;
            from = way[next++];
        } else {
            from = from + Unit(ahead) * left;
            out.push_back(from);
            left = step;
        }
    }
    return out;
}

Line WithFrames(std::vector<Vec3> points, const FrameOptions& options) {
    Line line;
    line.points = std::move(points);
    if (line.points.size() < 2) {
        line.frames.resize(line.points.size());
        return line;
    }
    const auto along = DirectionsOf(line.points, options.closed);
    std::vector<Vec3> sides;
    Vec3 side = options.across ? *options.across : SideOf(options.up, along[0]);
    for (const auto& direction : along) {
        side = Unit(Beside(options.across.value_or(side), direction));
        sides.push_back(side);
    }
    // Around a ring that is not flat, the frames can come back turned. Spread that over all of them.
    double twist = 0.0;
    if (options.closed && !options.across) {
        twist = std::atan2(Dot(Cross(sides.back(), sides.front()), along[0]), Dot(sides.back(), sides.front()));
    }
    for (std::size_t i = 0; i < along.size(); ++i) {
        const double share = static_cast<double>(i) / static_cast<double>(along.size() - 1);
        const Vec3 y = Turned(RotationAbout(along[i] * (twist * share)), sides[i]);
        line.frames.push_back(FromAxes(along[i], y, Cross(along[i], y)));
    }
    return line;
}

Line Between(const Line& from, const Line& to, double progress, const Hold& hold) {
    const std::size_t count = std::min(from.points.size(), to.points.size());
    if (count < 2) {
        return to;
    }
    // From each point to the next, seen from its frame: these are the same wherever the part is.
    const auto stepOf = [](const Line& line, std::size_t i) { return Turned(Back(line.frames[i]), line.points[i + 1] - line.points[i]); };
    const auto bendOf = [](const Line& line, std::size_t i) { return AxisOf(Back(line.frames[i]) * line.frames[i + 1]); };
    const auto step = [&](std::size_t i) {
        const Vec3 a = stepOf(from, i);
        const Vec3 b = stepOf(to, i);
        return Unit(Mix(a, b, progress)) * (Length(a) * (1.0 - progress) + Length(b) * progress);
    };
    const auto bend = [&](std::size_t i) { return RotationAbout(Mix(bendOf(from, i), bendOf(to, i), progress)); };

    Line out;
    out.points.resize(count);
    out.frames.resize(count);
    const auto start = static_cast<std::size_t>(std::lround(std::clamp(hold.at, 0.0, 1.0) * static_cast<double>(count - 1)));
    out.points[start] = Mix(from.points[start], to.points[start], progress);
    out.frames[start] = from.frames[start] * RotationAbout(AxisOf(Back(from.frames[start]) * to.frames[start]) * progress);
    for (std::size_t i = start; i + 1 < count; ++i) {
        out.points[i + 1] = out.points[i] + Turned(out.frames[i], step(i));
        out.frames[i + 1] = out.frames[i] * bend(i);
    }
    for (std::size_t i = start; i > 0; --i) {
        out.frames[i - 1] = out.frames[i] * Back(bend(i - 1));
        out.points[i - 1] = out.points[i] - Turned(out.frames[i - 1], step(i - 1));
    }
    if (hold.bothEnds) {
        const Vec3 first = Mix(from.points[0], to.points[0], progress) - out.points[0];
        const Vec3 last = Mix(from.points[count - 1], to.points[count - 1], progress) - out.points[count - 1];
        for (std::size_t i = 0; i < count; ++i) {
            out.points[i] = out.points[i] + Mix(first, last, static_cast<double>(i) / static_cast<double>(count - 1));
        }
    }
    return out;
}

double TightestBend(const std::vector<Vec3>& points) {
    // The circle through three points. They are not next to each other, because the lines of CAD files have small corners.
    constexpr std::size_t kApart = 2;
    double radius = std::numeric_limits<double>::infinity();
    for (std::size_t i = kApart; i + kApart < points.size(); ++i) {
        const Vec3 a = points[i] - points[i - kApart];
        const Vec3 b = points[i + kApart] - points[i];
        const double twiceArea = Length(Cross(a, b));
        if (const double sizes = Length(a) * Length(b) * Length(a + b); twiceArea > 1e-9 * sizes) {
            radius = std::min(radius, sizes / twiceArea / 2.0);
        }
    }
    return radius;
}

} // namespace instructor::flexible
