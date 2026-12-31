#include "instructor/tools/tool_library.hpp"

#include "designs.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <regex>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace instructor::tools {

namespace {

struct Size {
    std::string name;
    std::function<Parts()> make;
};

struct Design {
    std::string id;
    std::string name;
    std::vector<Size> sizes;
    bool isSizeTheSetting = true;
};

std::string Millimeters(double value) {
    std::string text = std::to_string(value);
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') {
        text.pop_back();
    }
    return text + " mm";
}

constexpr double kInch = 25.4;

/// A size that is written as a fraction
struct InchSize {
    const char* name;
    double value; // In inches
};

std::string Inches(const InchSize& size) {
    return std::string(size.name) + " inch";
}

Design HexKeys() {
    Design design{"hex_key", "Hex key", {}};
    // Flats, short arm and long arm as in ISO 2936, with the largest lengths that it allows
    for (const HexKeySize size : {HexKeySize{1.5, 15.5, 46.5}, {2, 18, 52}, {2.5, 20.5, 58.5}, {3, 23, 66}, {4, 29, 74}, {5, 33, 85}, {6, 38, 96}, {8, 44, 108},
                                  {10, 50, 122}, {12, 57, 137}, {14, 70, 154}}) {
        design.sizes.push_back({Millimeters(size.flats), [size] { return HexKey(size); }});
    }
    struct InchKey {
        InchSize flats;
        double shortArm;
        double longArm;
    };
    // The same from ASME B18.3, short series, in inches
    for (const InchKey& key : {InchKey{{"1/16", 0.0625}, 0.656, 1.844}, {{"5/64", 0.078125}, 0.703, 1.969}, {{"3/32", 0.09375}, 0.750, 2.094},
                               {{"7/64", 0.109375}, 0.797, 2.219}, {{"1/8", 0.125}, 0.844, 2.344}, {{"9/64", 0.140625}, 0.891, 2.469},
                               {{"5/32", 0.15625}, 0.938, 2.594}, {{"3/16", 0.1875}, 1.031, 2.844}, {{"7/32", 0.21875}, 1.125, 3.094},
                               {{"1/4", 0.25}, 1.219, 3.344}, {{"5/16", 0.3125}, 1.344, 3.844}, {{"3/8", 0.375}, 1.469, 4.344},
                               {{"7/16", 0.4375}, 1.594, 4.844}, {{"1/2", 0.5}, 1.719, 5.344}}) {
        const HexKeySize size{key.flats.value * kInch, key.shortArm * kInch, key.longArm * kInch};
        design.sizes.push_back({Inches(key.flats), [size] { return HexKey(size); }});
    }
    return design;
}

Design HexBits() {
    Design design{"hex_bit", "Hex bit", {}};
    for (const double flats : {2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0}) {
        design.sizes.push_back({Millimeters(flats), [flats] { return HexBit(flats); }});
    }
    for (const InchSize& size : {InchSize{"5/64", 0.078125}, {"3/32", 0.09375}, {"7/64", 0.109375}, {"1/8", 0.125}, {"9/64", 0.140625}, {"5/32", 0.15625},
                                 {"3/16", 0.1875}, {"7/32", 0.21875}, {"1/4", 0.25}, {"5/16", 0.3125}}) {
        design.sizes.push_back({Inches(size), [flats = size.value * kInch] { return HexBit(flats); }});
    }
    return design;
}

Design LobeBits() {
    struct Lobes {
        const char* name;
        double outer;
        double inner;
    };
    Design design{"tx_bit", "TX bit", {}};
    // The nominal sizes of the recess in ISO 10664
    for (const Lobes size : {Lobes{"TX10", 2.80, 2.05}, {"TX15", 3.35, 2.40}, {"TX20", 3.95, 2.85}, {"TX25", 4.50, 3.25}, {"TX30", 5.60, 4.05}, {"TX40", 6.75, 4.85}}) {
        design.sizes.push_back({size.name, [size] { return LobeBit(size.outer, size.inner); }});
    }
    return design;
}

Design SlottedScrewdrivers() {
    struct Blade {
        const char* name;
        double thickness;
        double width;
        double length;
    };
    Design design{"slotted_screwdriver", "Slotted screwdriver", {}};
    // Tips from ISO 2380-1, lengths from ISO 2380-2
    for (const Blade size : {Blade{"0.6 x 3.5 mm", 0.6, 3.5, 100}, {"0.8 x 4 mm", 0.8, 4, 100}, {"1 x 5.5 mm", 1.0, 5.5, 125}, {"1.2 x 6.5 mm", 1.2, 6.5, 150},
                             {"1.2 x 8 mm", 1.2, 8, 175}}) {
        design.sizes.push_back({size.name, [size] { return SlottedScrewdriver(size.thickness, size.width, size.length); }});
    }
    return design;
}

Design CrossScrewdrivers() {
    struct Blade {
        const char* name;
        double point;
        double shaft;
        double length;
    };
    Design design{"cross_screwdriver", "Cross-head screwdriver", {}};
    // Points and shafts from ISO 8764-1
    for (const Blade size : {Blade{"PH1", 1.3, 4.5, 80}, {"PH2", 2.3, 6, 100}, {"PH3", 3.8, 8, 150}}) {
        design.sizes.push_back({size.name, [size] { return CrossScrewdriver(size.point, size.shaft, size.length); }});
    }
    return design;
}

Design CombinationWrenches() {
    struct Wrench {
        double flats;
        double length;
    };
    Design design{"combination_wrench", "Combination wrench", {}};
    for (const Wrench size : {Wrench{7, 110}, {8, 120}, {9, 130}, {10, 140}, {11, 150}, {13, 170}, {14, 180}, {16, 200}, {17, 210}, {18, 220}, {19, 230},
                              {21, 250}, {22, 260}, {24, 280}}) {
        design.sizes.push_back({Millimeters(size.flats), [size] { return CombinationWrench(size.flats, size.length); }});
    }
    struct InchWrench {
        InchSize flats;
        double length; // In millimeters
    };
    for (const InchWrench& wrench : {InchWrench{{"1/4", 0.25}, 100}, {{"5/16", 0.3125}, 120}, {{"11/32", 0.34375}, 130}, {{"3/8", 0.375}, 140},
                                     {{"7/16", 0.4375}, 150}, {{"1/2", 0.5}, 170}, {{"9/16", 0.5625}, 180}, {{"5/8", 0.625}, 200}, {{"11/16", 0.6875}, 210},
                                     {{"3/4", 0.75}, 230}, {{"13/16", 0.8125}, 250}, {{"7/8", 0.875}, 260}, {{"15/16", 0.9375}, 280}, {{"1", 1.0}, 290}}) {
        const Wrench size{wrench.flats.value * kInch, wrench.length};
        design.sizes.push_back({Inches(wrench.flats), [size] { return CombinationWrench(size.flats, size.length); }});
    }
    return design;
}

struct SocketSizes {
    const char* id;    // "1_4"
    const char* drive; // "1/4 inch drive"
    Drive square;
    std::vector<double> millimeters;
    std::vector<InchSize> inches;
};

Design Sockets(const std::string& id, const std::string& name, const SocketStyle& style, const SocketSizes& all) {
    Design design{id + "_" + all.id, name + ", " + all.drive, {}};
    for (const double flats : all.millimeters) {
        design.sizes.push_back({Millimeters(flats), [drive = all.square, style, flats] { return Socket(drive, style, flats); }});
    }
    for (const auto& size : all.inches) {
        design.sizes.push_back({Inches(size), [drive = all.square, style, flats = size.value * kInch] { return Socket(drive, style, flats); }});
    }
    return design;
}
/// The sizes that are common for each drive
const std::vector<SocketSizes>& CommonSockets() {
    static const std::vector<SocketSizes> all{
           {"1_4", "1/4 inch drive", Drive::Quarter, {4, 5, 5.5, 6, 7, 8, 9, 10, 11, 12, 13, 14},
                    {{"5/32", 0.15625}, {"3/16", 0.1875}, {"7/32", 0.21875}, {"1/4", 0.25}, {"9/32", 0.28125}, {"5/16", 0.3125}, {"11/32", 0.34375},
                     {"3/8", 0.375}, {"7/16", 0.4375}, {"1/2", 0.5}, {"9/16", 0.5625}}},
            {"3_8", "3/8 inch drive", Drive::ThreeEighths, {6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24},
                    {{"1/4", 0.25}, {"5/16", 0.3125}, {"3/8", 0.375}, {"7/16", 0.4375}, {"1/2", 0.5}, {"9/16", 0.5625}, {"5/8", 0.625}, {"11/16", 0.6875},
                     {"3/4", 0.75}, {"13/16", 0.8125}, {"7/8", 0.875}, {"15/16", 0.9375}, {"1", 1.0}}},
            {"1_2", "1/2 inch drive", Drive::Half, {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 27, 30, 32, 36},
                    {{"3/8", 0.375}, {"7/16", 0.4375}, {"1/2", 0.5}, {"9/16", 0.5625}, {"5/8", 0.625}, {"11/16", 0.6875}, {"3/4", 0.75}, {"13/16", 0.8125},
                     {"7/8", 0.875}, {"15/16", 0.9375}, {"1", 1.0}, {"1-1/16", 1.0625}, {"1-1/8", 1.125}, {"1-3/16", 1.1875}, {"1-1/4", 1.25},
                     {"1-5/16", 1.3125}, {"1-3/8", 1.375}, {"1-7/16", 1.4375}, {"1-1/2", 1.5}}},
            {"3_4", "3/4 inch drive", Drive::ThreeQuarters, {19, 21, 22, 24, 27, 30, 32, 36, 41, 46, 50},
                    {{"3/4", 0.75}, {"13/16", 0.8125}, {"7/8", 0.875}, {"15/16", 0.9375}, {"1", 1.0}, {"1-1/16", 1.0625}, {"1-1/8", 1.125}, {"1-3/16", 1.1875},
                     {"1-1/4", 1.25}, {"1-5/16", 1.3125}, {"1-3/8", 1.375}, {"1-7/16", 1.4375}, {"1-1/2", 1.5}, {"1-5/8", 1.625}, {"1-11/16", 1.6875},
                     {"1-3/4", 1.75}, {"1-13/16", 1.8125}, {"1-7/8", 1.875}, {"2", 2.0}}}};
    return all;
}

std::vector<Design> AllSockets() {
    std::vector<Design> all;
    for (const auto& [id, name, style] : {std::tuple{"socket", "Socket", SocketStyle{}}, {"deep_socket", "Deep socket", SocketStyle{true, false}},
                                          {"impact_socket", "Impact socket", SocketStyle{false, true}},
                                          {"deep_impact_socket", "Deep impact socket", SocketStyle{true, true}}}) {
        for (const auto& sizes : CommonSockets()) {
            all.push_back(Sockets(id, name, style, sizes));
        }
    }
    return all;
}
std::vector<Design> MakeDesigns() {
    std::vector<Design> all{HexKeys(), HexBits(), LobeBits(), SlottedScrewdrivers(), CrossScrewdrivers(), CombinationWrenches()};
    std::ranges::move(AllSockets(), std::back_inserter(all));
    all.push_back({"ratchet",
                   "Ratchet",
                   {{"1/4 inch", [] { return Ratchet(Drive::Quarter); }},
                    {"3/8 inch", [] { return Ratchet(Drive::ThreeEighths); }},
                    {"1/2 inch", [] { return Ratchet(Drive::Half); }},
                    {"3/4 inch", [] { return Ratchet(Drive::ThreeQuarters); }}}});
    all.push_back({"torque_wrench",
                   "Torque wrench",
                   {{"5 to 25 Nm", [] { return TorqueWrench({6.35, 290.0}); }},
                    {"20 to 100 Nm", [] { return TorqueWrench({12.7, 400.0}); }},
                    {"40 to 200 Nm", [] { return TorqueWrench({12.7, 510.0}); }}},
                   false});
    all.push_back({"hammer", "Hammer", {{"300 g", [] { return Hammer({23.0, 105.0, 300.0}); }}, {"500 g", [] { return Hammer({27.0, 118.0, 320.0}); }}}});
    return all;
}

const std::vector<Design>& Designs() {
    static const std::vector<Design> all = MakeDesigns();
    return all;
}

/// Without spaces and capital letters, so that "5mm" is "5 mm"
std::string Plain(std::string_view text) {
    std::string plain;
    for (const char c : text) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            plain += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return plain;
}

/// A size as an author writes it: 1/4", 1/4 in and 1/4 inches are the same.
std::string PlainSize(std::string_view text) {
    std::string plain = Plain(text);
    for (const std::string_view unit : {"\"", "inches", "in.", "in"}) {
        if (plain.ends_with(unit)) {
            return plain.substr(0, plain.size() - unit.size()) + "inch";
        }
    }
    return plain;
}

/// In newton meters. 0 when the text is not a torque.
double TorqueIn(std::string_view text) {
    struct Unit {
        std::string_view name;
        double newtonMeters;
    };
    std::string plain = Plain(text);
    std::erase_if(plain, [](char c) { return c == '-' || c == '*'; });
    for (const Unit& unit : {Unit{"nm", 1.0}, {"ftlb", 1.355818}, {"ftlbs", 1.355818}, {"lbft", 1.355818}, {"inlb", 0.1129848}, {"inlbs", 0.1129848}, {"lbin", 0.1129848}}) {
        if (plain.ends_with(unit.name)) {
            return std::strtod(plain.c_str(), nullptr) * unit.newtonMeters;
        }
    }
    return 0.0;
}

/// The largest torque in "20 to 100 Nm"
double LargestTorque(const std::string& range) {
    constexpr std::string_view kTo = " to ";
    const auto to = range.find(kTo);
    return to == std::string::npos ? 0.0 : std::strtod(range.c_str() + to + kTo.size(), nullptr);
}

} // namespace

std::optional<ToolChoice> FindTool(std::string_view name, std::string_view setting) {
    const std::string wanted = PlainSize(setting);
    const double torque = TorqueIn(setting);
    for (const auto& kind : ToolKinds()) {
        // "Socket" alone is one with any drive. The smallest that has the size comes first.
        if (Plain(kind.name) != Plain(name) && Plain(kind.name.substr(0, kind.name.find(','))) != Plain(name)) {
            continue;
        }
        for (const auto& size : kind.sizes) {
            if (Plain(size) == wanted || (!kind.isSizeTheSetting && torque > 0.0 && torque <= LargestTorque(size))) {
                return ToolChoice{kind.id, size};
            }
        }
    }
    return std::nullopt;
}

std::string PictureFile(const ToolChoice& tool) {
    std::string name = tool.kind + "_" + tool.size + ".jpg";
    std::ranges::replace(name, ' ', '_');
    std::ranges::replace(name, '/', '-');
    return name;
}

const std::vector<ToolKind>& ToolKinds() {
    static const std::vector<ToolKind> all = [] {
        std::vector<ToolKind> kinds;
        for (const auto& design : Designs()) {
            ToolKind kind{design.id, design.name, {}, design.isSizeTheSetting};
            for (const auto& size : design.sizes) {
                kind.sizes.push_back(size.name);
            }
            kinds.push_back(std::move(kind));
        }
        return kinds;
    }();
    return all;
}

std::optional<HexGrip> HexGripOf(const ToolChoice& tool) {
    const bool isInside = tool.kind == "hex_key" || tool.kind == "hex_bit";
    const bool isWrench = tool.kind == "combination_wrench";
    if (!isInside && !isWrench && tool.kind.find("socket") == std::string::npos) {
        return std::nullopt;
    }
    // "5.5 mm", "3/8 inch", "1-1/2 inch" or "2 inch"
    static const std::regex kSize(R"((?:(\d+)-)?(\d+(?:\.\d+)?)(?:/(\d+))? (mm|inch))");
    std::smatch size;
    if (!std::regex_match(tool.size, size, kSize)) {
        return std::nullopt;
    }
    const double whole = size[1].matched ? std::stod(size[1]) : 0.0;
    const double part = std::stod(size[2]) / (size[3].matched ? std::stod(size[3]) : 1.0);
    return HexGrip{(whole + part) * (size[4] == "inch" ? kInch : 1.0), isInside, isWrench};
}

core::Result<core::Model> MakeTool(std::string_view kind, std::string_view size) {
    using Out = core::Result<core::Model>;
    const auto design = std::ranges::find(Designs(), kind, &Design::id);
    if (design == Designs().end()) {
        return Out::Failure("The library has no such tool.");
    }
    const auto wanted = std::ranges::find(design->sizes, size, &Size::name);
    if (wanted == design->sizes.end()) {
        return Out::Failure("The library does not have the tool in this size.");
    }
    try {
        core::Model model;
        model.name = design->name + ", " + wanted->name;
        model.roots = wanted->make();
        AssignIdsFromNames(model);
        return Out::Success(std::move(model));
    } catch (const std::exception& problem) { // Also from Open CASCADE
        return Out::Failure(std::string("The tool cannot be made: ") + problem.what());
    }
}

} // namespace instructor::tools
