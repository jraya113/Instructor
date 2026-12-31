#include "instructor/flexible/middle_line.hpp"

#include "instructor/flexible/line.hpp"
#include "vectors.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <numbers>
#include <numeric>
#include <queue>
#include <tuple>
#include <utility>

namespace instructor::flexible {

namespace {

using Ways = std::vector<double>;

constexpr int kRounds = 5;             // Of cutting the part at right angles to the line. Three are nearly always enough.
constexpr double kSamePlace = 1000.0;  // Points are the same when they are the same in thousandths of a millimeter
constexpr double kLeastSlender = 3.0;  // A part that is not this many times as long as thick has no line.
constexpr double kFar = std::numeric_limits<double>::max();

/// The triangles, with the points that are at the same place joined, so that it is possible to walk over them.
class Surface {
public:
    Surface(const Mesh& mesh, const std::optional<Vec3>& across) : across_(across) {
        std::map<std::tuple<std::int64_t, std::int64_t, std::int64_t>, std::size_t> known;
        const auto idOf = [&](std::uint32_t point) {
            const auto& p = mesh.points[point];
            const auto round = [](double value) { return static_cast<std::int64_t>(std::llround(value * kSamePlace)); };
            const auto [entry, isNew] = known.try_emplace({round(p.x), round(p.y), round(p.z)}, points_.size());
            if (isNew) {
                points_.push_back(p);
            }
            return entry->second;
        };
        for (const auto& t : mesh.triangles) {
            triangles_.push_back({idOf(t[0]), idOf(t[1]), idOf(t[2])});
            area_ += AreaOf(triangles_.back());
        }
        neighbors_.resize(points_.size());
        for (const auto& t : triangles_) {
            for (std::size_t i = 0; i < 3; ++i) {
                neighbors_[t[i]].push_back(t[(i + 1) % 3]);
                neighbors_[t[(i + 1) % 3]].push_back(t[i]);
            }
        }
    }

    using Triangle = std::array<std::size_t, 3>;

    [[nodiscard]] const std::vector<Vec3>& Points() const { return points_; }
    [[nodiscard]] const std::vector<Triangle>& Triangles() const { return triangles_; }
    [[nodiscard]] double Area() const { return area_; }
    [[nodiscard]] double AreaOf(const Triangle& t) const { return Length(Cross(points_[t[1]] - points_[t[0]], points_[t[2]] - points_[t[0]])) / 2.0; }
    [[nodiscard]] Vec3 MiddleOf(const Triangle& t) const { return (points_[t[0]] + points_[t[1]] + points_[t[2]]) * (1.0 / 3.0); }

    /// How far each point is from `start` over the surface. For a sheet, only the way at right angles to `across` counts.
    [[nodiscard]] Ways WaysFrom(std::size_t start) const {
        Ways ways(points_.size(), kFar);
        ways[start] = 0.0;
        using Entry = std::pair<double, std::size_t>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
        open.push({0.0, start});
        while (!open.empty()) {
            const auto [way, point] = open.top();
            open.pop();
            if (way > ways[point]) {
                continue;
            }
            for (const auto next : neighbors_[point]) {
                const double there = way + Length(Beside(points_[next] - points_[point], across_));
                if (there < ways[next] - 1e-9) {
                    ways[next] = there;
                    open.push({there, next});
                }
            }
        }
        return ways;
    }

    /// The middle of where these triangles cross a plane. Empty when they do not.
    [[nodiscard]] std::optional<Vec3> MiddleOfCut(const std::vector<const Triangle*>& triangles, const Vec3& place, const Vec3& normal) const {
        double weight = 0.0;
        Vec3 sum;
        for (const auto* t : triangles) {
            std::array<double, 3> heights{};
            for (std::size_t i = 0; i < 3; ++i) {
                heights[i] = Dot(points_[(*t)[i]] - place, normal);
            }
            std::array<Vec3, 2> cut;
            std::size_t found = 0;
            for (std::size_t i = 0; i < 3 && found < 2; ++i) {
                const std::size_t j = (i + 1) % 3;
                if ((heights[i] < 0.0) != (heights[j] < 0.0)) {
                    cut[found++] = Mix(points_[(*t)[i]], points_[(*t)[j]], heights[i] / (heights[i] - heights[j]));
                }
            }
            if (found == 2) {
                const double size = Length(cut[1] - cut[0]);
                weight += size;
                sum = sum + (cut[0] + cut[1]) * (size / 2.0);
            }
        }
        return weight > 0.0 ? std::optional(sum * (1.0 / weight)) : std::nullopt;
    }

    /// The pieces that the triangles with a middle at between `from` and `to` hang together in
    [[nodiscard]] std::vector<std::vector<const Triangle*>> PiecesBetween(const Ways& ways, double from, double to) const {
        std::vector<std::size_t> group(points_.size());
        std::iota(group.begin(), group.end(), std::size_t{0});
        const auto rootOf = [&group](std::size_t i) {
            while (group[i] != i) {
                i = group[i] = group[group[i]];
            }
            return i;
        };
        std::vector<const Triangle*> inside;
        for (const auto& t : triangles_) {
            if (const double way = WayOf(ways, t); way >= from && way <= to) {
                inside.push_back(&t);
                group[rootOf(t[1])] = rootOf(t[0]);
                group[rootOf(t[2])] = rootOf(t[0]);
            }
        }
        std::map<std::size_t, std::vector<const Triangle*>> pieces;
        for (const auto* t : inside) {
            pieces[rootOf((*t)[0])].push_back(t);
        }
        std::vector<std::vector<const Triangle*>> out;
        for (auto& [root, piece] : pieces) {
            out.push_back(std::move(piece));
        }
        return out;
    }

    [[nodiscard]] static double WayOf(const Ways& ways, const Triangle& t) { return (ways[t[0]] + ways[t[1]] + ways[t[2]]) / 3.0; }

private:
    std::optional<Vec3> across_;
    std::vector<Vec3> points_;
    std::vector<Triangle> triangles_;
    std::vector<std::vector<std::size_t>> neighbors_;
    double area_ = 0.0;
};

std::size_t Farthest(const Ways& ways) {
    return static_cast<std::size_t>(std::max_element(ways.begin(), ways.end()) - ways.begin());
}

/// Finds the line for one part. `thick_` is about how thick it is, and says how far to look around.
class Finder {
public:
    Finder(const Surface& surface, int pieces, const std::optional<Vec3>& across) : surface_(surface), pieces_(pieces), across_(across) {}

    core::Result<MiddleLine> Find() {
        using Out = core::Result<MiddleLine>;
        ways_ = surface_.WaysFrom(Farthest(surface_.WaysFrom(0)));
        total_ = ways_[Farthest(ways_)];
        if (total_ == kFar) {
            return Out::Failure("The part has several bodies. Only a part with one body can bend.");
        }
        MiddleLine line;
        // Halfway from any point of a ring, there are two places: one on each side. In a hose, these are its two walls.
        if (const auto places = surface_.PiecesBetween(ways_, 0.45 * total_, 0.55 * total_); !across_ && places.size() == 2) {
            line.hollow = AreWallsOfHose(places[0], places[1]);
            line.closed = !line.hollow;
        }
        // The surface of a rod is its length times its girth, and the girth is at least twice its width.
        thick_ = across_ ? 3.0 * total_ / pieces_ : surface_.Area() / (line.closed ? 2.0 * total_ : total_) / 2.0;
        if (!across_ && total_ * (line.closed ? 2.0 : 1.0) < kLeastSlender * thick_) {
            return Out::Failure("The part is too thick for its length to be a cable or a cord.");
        }
        line.points = line.closed ? RoughRing() : RoughLine();
        for (int round = 0; round < kRounds && line.points.size() > 2; ++round) {
            line.points = Centered(Evenly(line.points, pieces_, LengthOf(line.points)), line.closed);
        }
        line.points = Evenly(line.points, pieces_, LengthOf(line.points));
        if (line.points.empty()) {
            return Out::Failure("No line was found through the part.");
        }
        if (line.closed) {
            line.points.back() = line.points.front();
        }
        return Out::Success(std::move(line));
    }

private:
    using Triangle = Surface::Triangle;

    /// Whether one of these pieces of the surface, each a tenth of the whole way long, lies inside the other. The two
    /// sides of a ring lie beside each other instead, so their middles are at least as far apart as the ring is thick.
    [[nodiscard]] bool AreWallsOfHose(const std::vector<const Triangle*>& a, const std::vector<const Triangle*>& b) const {
        double most = 0.0; // The larger surface
        std::array<Vec3, 2> middles;
        for (std::size_t i = 0; i < middles.size(); ++i) {
            double area = 0.0;
            for (const auto* t : i == 0 ? a : b) {
                area += surface_.AreaOf(*t);
                middles[i] = middles[i] + surface_.MiddleOf(*t) * surface_.AreaOf(*t);
            }
            middles[i] = middles[i] * (1.0 / std::max(area, 1e-12));
            most = std::max(most, area);
        }
        const double radius = most / (0.1 * total_) / (2.0 * std::numbers::pi);
        return Length(middles[0] - middles[1]) < radius;
    }

    /// The line of a sheet lies in one plane, in the middle of its width.
    [[nodiscard]] Vec3 InMiddleOfWidth(const Vec3& point) const {
        if (!across_) {
            return point;
        }
        double least = kFar;
        double most = -kFar;
        for (const auto& p : surface_.Points()) {
            least = std::min(least, Dot(p, *across_));
            most = std::max(most, Dot(p, *across_));
        }
        return Beside(point, across_) + *across_ * ((least + most) / 2.0);
    }

    /// The middles of what is equally far from one end. Such a band is about as long as the part is thick, because it
    /// lies across the part at a slant.
    [[nodiscard]] std::vector<Vec3> RoughLine() const {
        struct Band {
            double weight = 0.0;
            Vec3 sum;
        };
        std::vector<Band> bands(static_cast<std::size_t>(std::max(3L, std::lround(total_ / thick_))));
        for (const auto& t : surface_.Triangles()) {
            const auto at = static_cast<std::size_t>(Surface::WayOf(ways_, t) / total_ * static_cast<double>(bands.size()));
            auto& band = bands[std::min(at, bands.size() - 1)];
            const double weight = surface_.AreaOf(t);
            band.weight += weight;
            band.sum = band.sum + surface_.MiddleOf(t) * weight;
        }
        std::vector<Vec3> middles;
        for (const auto& band : bands) {
            if (band.weight > 0.0) {
                middles.push_back(InMiddleOfWidth(band.sum * (1.0 / band.weight)));
            }
        }
        return Smooth(middles);
    }

    /// The middle of a cut through the part near a place, without other parts of a ring that cross the plane too
    [[nodiscard]] std::optional<Vec3> MiddleNear(const Vec3& place, const Vec3& direction) const {
        std::vector<const Triangle*> near;
        for (const auto& t : surface_.Triangles()) {
            if (Length(surface_.MiddleOf(t) - place) < 1.5 * thick_) {
                near.push_back(&t);
            }
        }
        return surface_.MiddleOfCut(near, place, direction);
    }

    /// Goes once around a ring in small steps
    [[nodiscard]] std::vector<Vec3> RoughRing() const {
        const auto start = static_cast<std::size_t>(std::min_element(ways_.begin(), ways_.end()) - ways_.begin());
        const auto sides = surface_.PiecesBetween(ways_, 1.5 * thick_, 2.5 * thick_);
        if (sides.empty()) {
            return {};
        }
        Vec3 ahead;
        for (const auto* t : sides.front()) {
            ahead = ahead + surface_.MiddleOf(*t) * (1.0 / static_cast<double>(sides.front().size()));
        }
        Vec3 direction = Unit(ahead - surface_.Points()[start]);
        const auto first = MiddleNear(surface_.Points()[start], direction);
        if (!first) {
            return {};
        }
        const double step = std::min(thick_ / 2.0, 2.0 * total_ / pieces_);
        const auto most = static_cast<std::size_t>(4.0 * total_ / step); // Twice as many as it should take
        std::vector<Vec3> line{*first};
        direction = Unit(ahead - *first);
        while (line.size() < most) {
            const auto next = MiddleNear(line.back() + direction * step, direction);
            if (!next || Length(*next - line.back()) < 0.1 * step) {
                return {};
            }
            direction = Unit(Unit(*next - line.back()) + direction);
            line.push_back(*next);
            if (line.size() > 4 && Length(line.back() - line.front()) < step) {
                line.back() = line.front();
                return line;
            }
        }
        return {};
    }

    /// The line again, through the middles of cuts at right angles to it
    [[nodiscard]] std::vector<Vec3> Centered(const std::vector<Vec3>& line, bool closed) const {
        if (line.size() < 3) {
            return {};
        }
        const auto count = static_cast<std::ptrdiff_t>(line.size()) - 1;
        // Only the triangles near the cut, and not those of another loop of a coil
        const auto reach = static_cast<std::ptrdiff_t>(std::ceil(thick_ / (LengthOf(line) / static_cast<double>(count)))) + 2;
        std::vector<std::vector<const Triangle*>> near(line.size());
        for (const auto& t : surface_.Triangles()) {
            const auto piece = static_cast<std::ptrdiff_t>(NearestPlace(line, surface_.MiddleOf(t), across_).piece);
            for (auto k = piece - reach; k <= piece + reach; ++k) {
                if (closed) {
                    near[static_cast<std::size_t>(((k % count) + count) % count)].push_back(&t);
                } else if (k >= 0 && k <= count) {
                    near[static_cast<std::size_t>(k)].push_back(&t);
                }
            }
        }
        std::vector<Vec3> middles;
        for (auto k = closed ? std::ptrdiff_t{0} : std::ptrdiff_t{1}; k < count; ++k) {
            const auto i = static_cast<std::size_t>(k);
            const Vec3& before = line[k == 0 ? static_cast<std::size_t>(count) - 1 : i - 1];
            if (const auto middle = surface_.MiddleOfCut(near[i], line[i], Unit(line[i + 1] - before))) {
                middles.push_back(InMiddleOfWidth(*middle));
            }
        }
        if (closed) {
            if (!middles.empty()) {
                middles.push_back(middles.front());
            }
            return middles;
        }
        return WithEnds(middles);
    }

    /// Cuts close to an end can miss a part of it. So the line goes on from a bit before, up to the last point of the part.
    [[nodiscard]] std::vector<Vec3> WithEnds(const std::vector<Vec3>& middles) const {
        const auto left = std::min<std::size_t>(3, middles.size() / 4);
        if (middles.size() < 2 * left + 3) {
            return {};
        }
        const std::vector<Vec3> inner(middles.begin() + static_cast<std::ptrdiff_t>(left), middles.end() - static_cast<std::ptrdiff_t>(left));
        const auto start = Onward(inner[2], inner[1], inner[0], 4 * left + 4, false);
        const auto end = Onward(inner[inner.size() - 3], inner[inner.size() - 2], inner.back(), 4 * left + 4, true);
        std::vector<Vec3> out(start.rbegin(), start.rend());
        out.insert(out.end(), inner.begin(), inner.end());
        out.insert(out.end(), end.begin(), end.end());
        return out;
    }

    /// Goes on from `c` with the same bend as from `a` over `b` to `c`
    [[nodiscard]] std::vector<Vec3> Onward(const Vec3& a, const Vec3& b, const Vec3& c, std::size_t most, bool isEnd) const {
        const double step = Length(c - b);
        Vec3 direction = Unit(c - b);
        const Vec3 axis = Cross(Unit(b - a), direction);
        const double sine = Length(axis);
        const double angle = std::atan2(sine, Dot(Unit(b - a), direction));
        const auto bend = sine > 1e-9 ? RotationAbout(axis * (angle / sine)) : Rotation{};
        std::vector<Vec3> out;
        Vec3 from = c;
        while (out.size() < most) {
            direction = Turned(bend, direction);
            double ahead = 0.0;
            for (std::size_t i = 0; i < surface_.Points().size(); ++i) {
                // The way over the surface tells the ends apart. Those of a sheet around a pipe nearly touch.
                const double way = isEnd ? total_ - ways_[i] : ways_[i];
                const Vec3 to = surface_.Points()[i] - from;
                if (way < total_ / 3.0 && Length(Beside(to, across_)) < 2.0 * thick_) {
                    ahead = std::max(ahead, Dot(to, direction));
                }
            }
            if (ahead < 0.01 * step) {
                break;
            }
            from = from + direction * std::min(step, ahead);
            out.push_back(from);
            if (ahead <= step) {
                break;
            }
        }
        return out;
    }

    const Surface& surface_;
    int pieces_;
    std::optional<Vec3> across_;
    Ways ways_;           // From one end of the part, or from some point of a ring
    double total_ = 0.0;  // To the other end, or to the opposite side
    double thick_ = 0.0;
};

} // namespace

core::Result<MiddleLine> FindMiddleLine(const Mesh& mesh, int pieces, const std::optional<Vec3>& across) {
    if (mesh.triangles.empty() || pieces < 4) {
        return core::Result<MiddleLine>::Failure("The part has no surface to find a line in.");
    }
    const auto direction = across ? std::optional(Unit(*across)) : std::nullopt;
    const Surface surface(mesh, direction);
    return Finder(surface, pieces, direction).Find();
}

} // namespace instructor::flexible
