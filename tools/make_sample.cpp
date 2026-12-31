// Makes the sample assembly in samples/: a shaft in a bearing block on a base plate.
//
//     instructor_make_sample <folder>

#include "instructor/core/project_file.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using instructor::core::Color;
using instructor::core::Node;
using instructor::core::NoteKind;
using instructor::core::Project;
using instructor::core::Shape;
using instructor::core::Vec3;
using spark3d::kernel::BooleanOp;
using spark3d::kernel::KernelAdapter;
namespace io = spark3d::io;

constexpr int kPointsOfEdges = 96; // So that circles look round
constexpr double kPlateTop = 8.0;
constexpr double kBlockTop = 48.0;
constexpr Vec3 kUp{0.0, 0.0, 1.0};
constexpr Vec3 kAlongY{0.0, 1.0, 0.0};

template <typename Result>
auto Need(Result result) {
    if (!result) {
        throw std::runtime_error(result.error);
    }
    return std::move(result.value);
}

Shape Cylinder(double diameter, double length, const Vec3& start, const Vec3& direction) {
    return Need(KernelAdapter::MakeCylinder(diameter / 2.0, length, {start, direction}));
}

Shape Cut(const Shape& from, const Shape& tool) {
    return Need(KernelAdapter::Boolean(from, tool, BooleanOp::Cut));
}

/// The base plate has its middle at the origin. The screws are at x = -18 and x = 18.
Shape BasePlate() {
    auto plate = Need(KernelAdapter::MakeBox(100, 60, kPlateTop, {-50, -30, 0}));
    for (const double x : {-42.0, 42.0}) {
        for (const double y : {-22.0, 22.0}) {
            plate = Cut(plate, Cylinder(6.6, kPlateTop, {x, y, 0}, kUp));
        }
    }
    for (const double x : {-18.0, 18.0}) {
        plate = Cut(plate, Cylinder(5.0, kPlateTop, {x, 0, 0}, kUp)); // For an M6 thread
    }
    return plate;
}

Shape BearingBlock() {
    auto block = Need(KernelAdapter::MakeBox(50, 24, kBlockTop - kPlateTop, {-25, -12, kPlateTop}));
    block = Cut(block, Cylinder(16.0, 24, {0, -12, 30}, kAlongY));
    for (const double x : {-18.0, 18.0}) {
        block = Cut(block, Cylinder(6.6, kBlockTop - kPlateTop, {x, 0, kPlateTop}, kUp));
    }
    return block;
}

/// An M6 x 45 screw, without its thread.
Shape Screw(double x) {
    const auto head = Cylinder(10.0, 6.0, {x, 0, kBlockTop}, kUp);
    const auto shank = Cylinder(5.0, 45.0, {x, 0, kBlockTop - 45.0}, kUp);
    const auto screw = Need(KernelAdapter::Boolean(head, shank, BooleanOp::Fuse));
    std::vector<spark3d::kernel::Vec2> hexagon; // The recess for a 5 mm key
    for (int i = 0; i < 6; ++i) {
        const double angle = i * std::numbers::pi / 3.0;
        hexagon.push_back({5.0 / std::numbers::sqrt3 * std::cos(angle), 5.0 / std::numbers::sqrt3 * std::sin(angle)});
    }
    const auto face = Need(KernelAdapter::MakePolygonFace(hexagon, {{x, 0, kBlockTop + 3.0}, kUp, {1.0, 0.0, 0.0}}));
    return Cut(screw, Need(KernelAdapter::Extrude(face, kUp, 3.0)));
}

Project Sample() {
    constexpr Color kSteel{0.70, 0.73, 0.78};
    constexpr Color kDark{0.25, 0.27, 0.30};
    constexpr Color kBronze{0.80, 0.58, 0.30};
    Project project;
    project.title = "Shaft support";
    project.model.name = "Shaft support";
    project.model.file = "shaft_support.step";
    project.model.roots = {{"",
                            "Shaft support",
                            {},
                            std::nullopt,
                            {{"", "Base plate", BasePlate(), kSteel, {}},
                             {"", "Bearing block", BearingBlock(), kBronze, {}},
                             {"", "Screws", {}, std::nullopt, {{"", "Screw left", Screw(-18), kDark, {}}, {"", "Screw right", Screw(18), kDark, {}}}},
                             {"", "Shaft", Cylinder(15.9, 80, {0, -40, 30}, kAlongY), kSteel, {}}}}};
    AssignIdsFromNames(project.model);

    const std::string unit = "Shaft support/";
    auto& plate = project.AddStep(project.steps.size());
    plate.title = "Lay out the base plate";
    plate.text = "Put the base plate on the bench with the two threaded holes facing up.";
    plate.parts = {unit + "Base plate"};
    plate.notes = {{NoteKind::Caution, "Remove chips and burrs first. They keep the block from sitting flat."}};

    auto& block = project.AddStep(project.steps.size());
    block.title = "Place the bearing block";
    block.text = "Put the bearing block on the plate, with its two holes over the threaded holes.";
    block.parts = {unit + "Bearing block"};

    auto& screws = project.AddStep(project.steps.size());
    screws.title = "Fasten the block";
    screws.text = "Turn in both M6 x 45 screws by hand. Then tighten them in turns.";
    screws.parts = {unit + "Screws"};
    screws.fasteners = {{"Socket head cap screw ISO 4762", "M6 x 45", "10 Nm", 2}};
    screws.tools = {{"Torque wrench", "10 Nm", 1, {}}, {"Hex bit", "5 mm", 1, {}}};
    screws.notes = {{NoteKind::Check, "Both screws are tightened to 10 Nm."}};

    auto& shaft = project.AddStep(project.steps.size());
    shaft.title = "Slide in the shaft";
    shaft.text = "Oil the shaft and slide it through the block, until it stands out equally on both sides.";
    shaft.parts = {unit + "Shaft"};
    shaft.tools = {{"Oil can", "", 1, {}}};
    shaft.notes = {{NoteKind::Warning, "The ends of the shaft can be sharp. Wear gloves."}, {NoteKind::Check, "The shaft turns freely by hand."}};
    return project;
}

/// Links a drawing of the finished block and plate, seen from the front, to the step that puts them together.
void AddDrawing(Project& project, const std::filesystem::path& folder) {
    const auto both = Need(KernelAdapter::Boolean(BasePlate(), BearingBlock(), BooleanOp::Fuse));
    const auto file = folder / "shaft_support_drawing.svg";
    Need(io::IoPipeline::ExportDrawingSvg(Need(io::IoPipeline::ProjectOrthographic(both, io::OrthoView::Front, kPointsOfEdges)), file, "Shaft support"));
    std::ifstream in(file, std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>(in), {});
    in.close();
    std::filesystem::remove(file); // The project has it now.
    project.steps[1].attachments = {{instructor::core::MediaKind::Drawing, project.AddMedia("front.svg", bytes), "Block on the plate, front"}};
}

io::AssemblyNode ForStep(const Node& node) {
    io::AssemblyNode out;
    out.name = node.name;
    out.shape = node.shape;
    if (node.color) {
        out.hasColor = true;
        out.color = {static_cast<float>(node.color->r), static_cast<float>(node.color->g), static_cast<float>(node.color->b), 1.0F};
    }
    for (const auto& child : node.children) {
        out.children.push_back(ForStep(child));
    }
    return out;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Name the folder for the files.\n";
        return 2;
    }
    try {
        const std::filesystem::path folder(argv[1]);
        auto project = Sample();
        AddDrawing(project, folder);
        io::AssemblyDocument document;
        document.roots = {ForStep(project.model.roots.front())};
        Need(io::IoPipeline::ExportStep(document, folder / "shaft_support.step"));
        Need(SaveProject(project, folder / "shaft_support.winst"));
    } catch (const std::exception& problem) {
        std::cerr << problem.what() << "\n";
        return 1;
    }
    return 0;
}
