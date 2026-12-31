#include "instructor/drawings/dxf_drawing.hpp"

#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/sketch_profile.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

namespace instructor::drawings {

namespace {

using spark3d::io::Polyline2D;
using spark3d::io::Sketch2DText;
using spark3d::kernel::Vec2;

constexpr double kSide = 4000.0; // The longer side of the picture in its own units, whatever the unit of the file is
constexpr double kLine = 3.0;
constexpr double kLetter = 0.72;      // The height of a capital letter in Arial, as a share of the size of the font
constexpr double kWidth = 0.75;       // How wide a letter is at most on average, as a share of its height. Only for the edge
constexpr double kNextLine = 5.0 / 3; // From one line of a text to the next, as a share of the height of the letters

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

std::vector<std::string> SplitLines(const std::string& words) {
    std::vector<std::string> lines;
    std::istringstream in(words);
    for (std::string line; std::getline(in, line);) {
        lines.push_back(line);
    }
    return lines;
}

/// One line of a text, beside the point that the drawing gives for the text
struct TextLine {
    std::string words;
    double down = 0.0; // From the point to the line that the letters stand on
};

std::vector<TextLine> TextLinesOf(const Sketch2DText& text) {
    std::vector<TextLine> out;
    const auto lines = SplitLines(text.words);
    const double next = text.height * kNextLine;
    const double all = next * (static_cast<double>(lines.size()) - 1.0);
    double down = 0.0;
    switch (text.up) {
    case spark3d::io::TextUp::Baseline: break;
    case spark3d::io::TextUp::Bottom: down = -all; break;
    case spark3d::io::TextUp::Middle: down = text.height - (all + text.height) / 2.0; break;
    case spark3d::io::TextUp::Top: down = text.height; break;
    }
    for (const auto& line : lines) {
        out.push_back({line, down});
        down += next;
    }
    return out;
}

std::vector<Sketch2DText> TextsOf(const spark3d::io::Sketch2DData& drawing) {
    std::vector<Sketch2DText> texts = drawing.texts;
    std::erase_if(texts, [](const auto& text) {
        return text.words.empty() || !std::isfinite(text.at.u) || !std::isfinite(text.at.v) || !std::isfinite(text.angleDegrees) ||
               !std::isfinite(text.height) || text.height <= 0.0;
    });
    return texts;
}

/// Makes room for a text. Its width is a guess, because the font is chosen where the picture is shown.
void AddText(Frame& frame, const Sketch2DText& text) {
    const double angle = text.angleDegrees * std::numbers::pi / 180.0;
    for (const auto& line : TextLinesOf(text)) {
        const double width = static_cast<double>(line.words.size()) * text.height * kWidth;
        const double left = text.across == spark3d::io::TextAcross::Left ? 0.0 : text.across == spark3d::io::TextAcross::Center ? -width / 2.0 : -width;
        for (const double across : {left, left + width}) {
            for (const double up : {-line.down, text.height - line.down}) {
                frame.Add({text.at.u + across * std::cos(angle) - up * std::sin(angle), text.at.v + across * std::sin(angle) + up * std::cos(angle)});
            }
        }
    }
}

std::string Escaped(const std::string& words) {
    std::string out;
    for (const char c : words) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        default: out += static_cast<unsigned char>(c) < 0x20 ? ' ' : c; // XML has no other control characters.
        }
    }
    return out;
}

/// `x` and `y` are the place of the text in the picture.
void WriteText(std::ostream& svg, const Sketch2DText& text, double x, double y, double scale) {
    const char* anchor = text.across == spark3d::io::TextAcross::Left ? "start" : text.across == spark3d::io::TextAcross::Center ? "middle" : "end";
    for (const auto& line : TextLinesOf(text)) {
        svg << "<text transform=\"translate(" << x << ' ' << y << ") rotate(" << -text.angleDegrees << ")\" x=\"0\" y=\"" << line.down * scale
            << "\" font-size=\"" << text.height * scale / kLetter << "\" text-anchor=\"" << anchor << "\">" << Escaped(line.words) << "</text>\n";
    }
}

} // namespace

core::Result<DxfDrawing> ReadDxf(const std::filesystem::path& file) {
    using Out = core::Result<DxfDrawing>;
    const auto read = spark3d::io::IoPipeline::ImportDxf(file, spark3d::io::DrawingNotes::Read);
    if (!read) {
        return Out::Failure(read.error);
    }
    const auto lines = LinesOf(read.value);
    const auto texts = TextsOf(read.value);
    Frame frame;
    for (const auto& line : lines) {
        std::ranges::for_each(line.points, [&frame](const Vec2& point) { frame.Add(point); });
    }
    for (const auto& text : texts) {
        AddText(frame, text);
    }
    const double longest = std::max(frame.right - frame.left, frame.top - frame.bottom);
    if ((lines.empty() && texts.empty()) || longest <= 0.0) {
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
    svg << "</g><g font-family=\"Arial, Helvetica, sans-serif\" fill=\"#000000\">\n";
    for (const auto& text : texts) {
        WriteText(svg, text, (text.at.u - frame.left) * scale + border, (frame.top - text.at.v) * scale + border, scale);
    }
    svg << "</g></svg>\n";
    int leftOut = 0;
    for (const auto& [kind, count] : read.value.skipped) {
        leftOut += count;
    }
    return Out::Success({svg.str(), leftOut});
}

} // namespace instructor::drawings
