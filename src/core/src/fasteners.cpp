#include "instructor/core/fasteners.hpp"

#include <algorithm>
#include <regex>
#include <string>

namespace instructor::core {

namespace {

std::string Trimmed(std::string text) {
    const auto start = text.find_first_not_of(" _-,");
    const auto end = text.find_last_not_of(" _-,");
    return start == std::string::npos ? std::string() : text.substr(start, end - start + 1);
}

Fastener FastenerFrom(const std::string& partName) {
    // The number of the copy: "Screw:2" in Spark3D and Inventor, "Screw<2>" in Alibre
    static const std::regex kCopy(R"((:\d+|<\d+>)$)");
    // "M6 x 45", "M8x1.25x30", "#4-40 UNC x 1/2 in", "4-40x0.375", "1/4-20 UNC"
    static const std::regex kSize(
        R"((M\d+(\.\d+)?|#?\d+(/\d+)?-\d+)( ?UN[CF])?( ?[xX] ?\d+(\.\d+)?([-/]\d+)*){0,2}( in\b)?)");
    const std::string name = std::regex_replace(partName, kCopy, "");
    Fastener fastener;
    std::smatch size;
    if (std::regex_search(name, size, kSize)) {
        fastener.size = size.str();
        fastener.name = Trimmed(Trimmed(size.prefix().str()) + " " + Trimmed(size.suffix().str()));
    } else {
        fastener.name = Trimmed(name);
    }
    std::replace(fastener.name.begin(), fastener.name.end(), '_', ' ');
    return fastener;
}

} // namespace

bool IsFastenerName(std::string_view name) {
    static const std::regex kWords(R"((screw|bolt|nut|washer|rivet|stud|SHCS|BHCS|FHCS)s?([^a-z]|$))", std::regex::icase);
    return std::regex_search(name.begin(), name.end(), kWords);
}

std::vector<Fastener> FastenersIn(const Model& model, const Step& step) {
    std::vector<Fastener> all;
    for (const auto* part : PartsOf(model)) {
        const bool isAdded = std::any_of(step.parts.begin(), step.parts.end(), [part](const auto& id) { return IsInNode(part->id, id); });
        if (!isAdded || !IsFastenerName(part->name)) {
            continue;
        }
        auto fastener = FastenerFrom(part->name);
        const auto same = std::find_if(all.begin(), all.end(), [&fastener](const auto& other) { return other.name == fastener.name && other.size == fastener.size; });
        if (same == all.end()) {
            all.push_back(std::move(fastener));
        } else {
            ++same->count;
        }
    }
    return all;
}

} // namespace instructor::core
