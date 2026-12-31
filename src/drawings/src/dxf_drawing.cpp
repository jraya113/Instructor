#include "instructor/drawings/dxf_drawing.hpp"

#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/sketch_profile.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <sstream>
#include <vector>

namespace instructor::drawings {

namespace {

using spark3d::io::Polyline2D;
using spark3d::kernel::Vec2;

constexpr double kSide = 4000.0; // The longer side of the picture in its own units, whatever the unit of the file is
constexpr double kLine = 3.0;

struct Frame {
    double left = std::numeric_limits<double>::max();
    double bottom = std::numeric_limits<double>::max();
    double right = std::numeric_limits<double>::lowest();
    double top = std::numeric_limits<double>::lowest();

    void Add(const Vec2& point) {
        left = std::min(left, point.u);
        right = std::max(right, point.u);
        bottom = std::min(bottom, point.v);
        top = std::max(top, point.v);
    }
};

std::vector<Polyline2D> LinesOf(const spark3d::io::Sketch2DData& drawing) {
    std::vector<Polyline2D> lines = drawing.polylines;
    for (const auto& each : drawing.segments) {
        lines.push_back({{each.start, each.end}, false});
    }
    for (const auto& each : drawing.curves) {
        lines.push_back({spark3d::kernel::SampleCurve(each.curve), false});
    }
    std::erase_if(lines, [](const auto& line) {
        return line.points.size() < 2 || !std::ranges::all_of(line.points, [](const Vec2& p) { return std::isfinite(p.u) && std::isfinite(p.v); });
    });
    return lines;
}

} // namespace

core::Result<DxfDrawing> ReadDxf(const std::filesystem::path& file) {
    using Out = core::Result<DxfDrawing>;
    const auto read = spark3d::io::IoPipeline::ImportDxf(file);
    if (!read) {
        return Out::Failure(read.error);
    }
    const auto lines = LinesOf(read.value);
    Frame frame;
    for (const auto& line : lines) {
        std::ranges::for_each(line.points, [&frame](const Vec2& point) { frame.Add(point); });
    }
    const double longest = std::max(frame.right - frame.left, frame.top - frame.bottom);
    if (lines.empty() || longest <= 0.0) {
        return Out::Failure("The drawing has no lines.");
    }
    const double scale = kSide / longest;
    const double border = kSide / 50.0;
    std::ostringstream svg;
    svg.imbue(std::locale::classic()); // Points in numbers, and no commas
    svg.precision(2);
    svg << std::fixed;
    const double width = (frame.right - frame.left) * scale + 2 * border;
    const double height = (frame.top - frame.bottom) * scale + 2 * border;
    svg << R"(<svg xmlns="http://www.w3.org/2000/svg" width=")" << width << R"(" height=")" << height << R"(" viewBox="0 0 )" << width << ' ' << height
        << R"("><g fill="none" stroke="#000000" stroke-width=")" << kLine << R"(" stroke-linecap="round" stroke-linejoin="round">)" << '\n';
    for (const auto& line : lines) {
        svg << (line.closed ? "<polygon points=\"" : "<polyline points=\"");
        for (const auto& point : line.points) { // Up is up in a DXF file, and down in a picture.
            svg << (point.u - frame.left) * scale + border << ',' << (frame.top - point.v) * scale + border << ' ';
        }
        svg << "\"/>\n";
    }
    svg << "</g></svg>\n";
    int leftOut = 0;
    for (const auto& [kind, count] : read.value.skipped) {
        leftOut += count;
    }
    return Out::Success({svg.str(), leftOut});
}

} // namespace instructor::drawings
