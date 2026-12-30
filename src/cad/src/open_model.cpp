#include "instructor/cad/open_model.hpp"

#include "instructor/core/project_file.hpp"
#include "instructor/spark/spark_model.hpp"
#include "spark3d/io/file_formats.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/mesh_shape.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <utility>

namespace instructor::cad {

namespace {

namespace io = spark3d::io;

std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

core::Node NodeFrom(io::AssemblyNode&& from) {
    core::Node node;
    node.name = std::move(from.name);
    node.shape = std::move(from.shape);
    if (from.hasColor) {
        node.color = core::Color{from.color.r, from.color.g, from.color.b};
    }
    for (auto& child : from.children) {
        core::Node inner = NodeFrom(std::move(child));
        if (!inner.shape.IsNull() || inner.IsAssembly()) { // An empty assembly has nothing to show.
            node.children.push_back(std::move(inner));
        }
    }
    return node;
}

core::Result<core::Model> ReadExchangeFile(const std::filesystem::path& path, const io::FileFormat& format) {
    using Out = core::Result<core::Model>;
    // ReadExactFile joins the faces of IGES files to solids, but makes one flat list of the parts. STEP files
    // have solids and an assembly tree, which is worth keeping.
    auto read = format.kind == io::FileKind::Step ? io::IoPipeline::ImportStep(path) : io::ReadExactFile(path);
    if (!read) {
        return Out::Failure("The file " + Utf8(path.filename()) + " cannot be read. " + read.error);
    }
    core::Model model;
    model.name = Utf8(path.stem());
    model.file = path;
    for (auto& root : read.value.roots) {
        core::Node node = NodeFrom(std::move(root));
        if (!node.shape.IsNull() || node.IsAssembly()) {
            model.roots.push_back(std::move(node));
        }
    }
    if (model.roots.empty()) {
        return Out::Failure("The file " + Utf8(path.filename()) + " has no parts.");
    }
    core::AssignIdsFromNames(model);
    return Out::Success(std::move(model));
}

core::Result<core::Model> ReadMeshes(const std::filesystem::path& path, const io::FileFormat& format) {
    using Out = core::Result<core::Model>;
    const std::string file = Utf8(path.filename());
    const auto read = io::ReadMeshFile(path);
    if (!read) {
        return Out::Failure("The file " + file + " cannot be read. " + read.error);
    }
    core::Model model;
    model.name = Utf8(path.stem());
    model.file = path;
    for (const auto& part : read.value) {
        core::Node node;
        node.name = part.name.empty() ? model.name : part.name;
        auto shape = spark3d::kernel::MakeMeshShape(part.mesh);
        if (shape) {
            node.shape = std::move(shape.value);
            model.roots.push_back(std::move(node));
        } else {
            model.warnings.push_back(node.name + " cannot be shown. " + shape.error);
        }
    }
    if (model.roots.empty()) {
        return Out::Failure("The file " + file + " has no parts.");
    }
    if (!format.knowsUnits) {
        model.warnings.push_back(file + " does not say its unit. It was read as millimeters.");
    }
    core::AssignIdsFromNames(model);
    return Out::Success(std::move(model));
}

} // namespace

std::vector<std::string> ModelEndings() {
    std::vector<std::string> endings{".spark", ".sparks", ".sparkp", ".spark3d", ".spark3dshow"};
    for (const auto& format : io::FileFormats()) {
        for (const auto ending : format.endings) {
            endings.push_back("." + std::string(ending));
        }
    }
    return endings;
}

core::Result<core::Model> OpenModel(const std::filesystem::path& path) try {
    using Out = core::Result<core::Model>;
    std::error_code failed;
    if (!std::filesystem::is_regular_file(path, failed)) {
        return Out::Failure("There is no file " + Utf8(path.filename()) + ".");
    }
    if (spark::IsSparkFile(path)) {
        return spark::ReadSparkModel(path);
    }
    const io::FileFormat* format = io::FormatOf(path);
    if (!format) {
        return Out::Failure("Instructor cannot open this kind of file yet: " + Utf8(path.filename()));
    }
    return format->isMesh ? ReadMeshes(path, *format) : ReadExchangeFile(path, *format);
} catch (const std::exception& problem) {
    return core::Result<core::Model>::Failure("The file " + Utf8(path.filename()) + " cannot be read. " + problem.what());
}

bool IsProjectFile(const std::filesystem::path& path) {
    std::string ending = Utf8(path.extension());
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ending == core::kProjectEnding;
}

core::Result<core::Project> OpenProject(const std::filesystem::path& path) {
    if (IsProjectFile(path)) {
        return core::LoadProject(path);
    }
    std::error_code failed;
    if (spark::IsSparkFile(path) && std::filesystem::is_regular_file(path, failed)) {
        return spark::ReadSparkProject(path);
    }
    auto model = OpenModel(path);
    if (!model) {
        return core::Result<core::Project>::Failure(std::move(model.error));
    }
    core::Project project;
    project.title = model.value.name;
    project.model = std::move(model.value);
    return core::Result<core::Project>::Success(std::move(project));
}

} // namespace instructor::cad
