#include "instructor/cad/open_model.hpp"

#include "instructor/core/model_link.hpp"
#include "instructor/core/project_file.hpp"
#include "instructor/spark/spark_model.hpp"
#include "copy_names.hpp"
#include "fbx_file.hpp"
#include "native_file.hpp"
#include "spark3d/io/file_formats.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/mesh_shape.hpp"
#include "spark3d/process/temporary_folder.hpp"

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

/// A STEP file can hold parts without any geometry. Their bounding box has no size.
bool HasGeometry(const core::Shape& shape) {
    const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(shape);
    return box && box.value.SizeX() + box.value.SizeY() + box.value.SizeZ() > 0.0;
}

void AddOnce(std::vector<std::string>& names, const std::string& name) {
    if (std::find(names.begin(), names.end(), name) == names.end()) {
        names.push_back(name);
    }
}

/// `notShown` gets the names of the parts without a shape.
core::Node NodeFrom(io::AssemblyNode&& from, std::vector<std::string>& notShown) {
    core::Node node;
    node.name = std::move(from.name);
    if (HasGeometry(from.shape)) {
        node.shape = std::move(from.shape);
    } else if (from.children.empty()) {
        AddOnce(notShown, node.name.empty() ? "a part without a name" : node.name);
    }
    if (from.hasColor) {
        node.color = core::Color{from.color.r, from.color.g, from.color.b};
    }
    for (auto& child : from.children) {
        core::Node inner = NodeFrom(std::move(child), notShown);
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
        core::Node node = NodeFrom(std::move(root), model.notShown);
        if (!node.shape.IsNull() || node.IsAssembly()) {
            model.roots.push_back(std::move(node));
        }
    }
    if (model.roots.empty()) {
        return Out::Failure("The file " + Utf8(path.filename()) + " has no parts.");
    }
    core::AssignIdsFromNames(model);
    NameCopies(model);
    return Out::Success(std::move(model));
}

/// "Bearing" from "Bearing<2>". Alibre numbers the parts of an assembly this way.
std::string WithoutNumber(const std::string& name) {
    const auto open = name.rfind('<');
    const bool numbered = open != std::string::npos && open > 0 && name.size() > open + 2 && name.back() == '>' &&
                          std::all_of(name.begin() + static_cast<std::ptrdiff_t>(open) + 1, name.end() - 1, [](unsigned char c) { return std::isdigit(c) != 0; });
    return numbered ? name.substr(0, open) : name;
}

void RemoveNumbers(std::vector<core::Node>& nodes) {
    for (auto& node : nodes) {
        node.name = WithoutNumber(node.name);
        RemoveNumbers(node.children);
    }
}

/// Parts whose files were not found, and those that are in the STEP file without a shape
void AddMissingParts(core::Model& model, const ConvertedFile& converted) {
    std::vector<std::string> all = converted.missingParts;
    for (const auto& name : model.notShown) {
        AddOnce(all, WithoutNumber(name));
    }
    model.notShown = std::move(all);
    if (!converted.missingParts.empty()) {
        model.warnings.push_back(MissingPartsText(converted.missingParts));
    }
    if (model.notShown.size() > converted.missingParts.size()) {
        model.warnings.push_back(core::NotShownText(model));
    }
}

core::Result<core::Model> ReadNativeFile(const std::filesystem::path& path) {
    using Out = core::Result<core::Model>;
    const spark3d::process::TemporaryFolder folder("instructor-import-");
    if (folder.Path().empty()) {
        return Out::Failure("There is no room for temporary files, so " + Utf8(path.filename()) + " cannot be read.");
    }
    auto converted = ConvertToStep(path, folder.Path());
    if (!converted) {
        return Out::Failure(std::move(converted.error));
    }
    const auto& missing = converted.value.missingParts;
    auto read = ReadExchangeFile(converted.value.step, *io::FormatOf(converted.value.step));
    if (!read) {
        // Without its parts, an assembly is empty. The reason helps more than the result.
        return Out::Failure("The file " + Utf8(path.filename()) + " has nothing to show. " +
                            (missing.empty() ? "Save it as STEP in the program that made it, and open the STEP file." : MissingPartsText(missing)));
    }
    core::Model& model = read.value;
    model.name = Utf8(path.stem());
    model.file = path;
    AddMissingParts(model, converted.value);
    RemoveNumbers(model.roots);
    if (model.roots.size() == 1) { // cadmpeg does not know the name of a single part.
        model.roots[0].name = model.name;
    }
    core::AssignIdsFromNames(model);
    return read;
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
            model.notShown.push_back(node.name);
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
    std::vector<std::string> endings{".spark", ".sparks", ".sparkp", ".spark3d", ".spark3dshow", ".fbx"};
    for (const auto& format : io::FileFormats()) {
        for (const auto ending : format.endings) {
            endings.push_back("." + std::string(ending));
        }
    }
    endings.insert(endings.end(), NativeEndings().begin(), NativeEndings().end());
    return endings;
}

std::vector<core::ModelInFile> ModelsIn(const std::filesystem::path& path) {
    return spark::IsSparkFile(path) ? spark::ModelsIn(path) : std::vector<core::ModelInFile>();
}

core::Result<core::Model> OpenModel(const std::filesystem::path& path, const std::string& document) try {
    using Out = core::Result<core::Model>;
    std::error_code failed;
    if (!std::filesystem::is_regular_file(path, failed)) {
        return Out::Failure("There is no file " + Utf8(path.filename()) + ".");
    }
    if (spark::IsSparkFile(path)) {
        return spark::ReadSparkModel(path, document);
    }
    if (IsNativeFile(path)) {
        return ReadNativeFile(path);
    }
    if (IsFbxFile(path)) {
        auto read = ReadFbxFile(path);
        if (read) {
            core::AssignIdsFromNames(read.value);
        }
        return read;
    }
    const io::FileFormat* format = io::FormatOf(path);
    if (!format) {
        return Out::Failure("Spark Assembler cannot open this kind of file yet: " + Utf8(path.filename()));
    }
    if (format->isMesh) {
        return ReadMeshes(path, *format);
    }
    auto read = ReadExchangeFile(path, *format);
    if (read && !read.value.notShown.empty()) {
        read.value.warnings.push_back(core::NotShownText(read.value));
    }
    return read;
} catch (const std::exception& problem) {
    return core::Result<core::Model>::Failure("The file " + Utf8(path.filename()) + " cannot be read. " + problem.what());
}

bool IsProjectFile(const std::filesystem::path& path) {
    std::string ending = Utf8(path.extension());
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ending == core::kProjectEnding;
}

namespace {

/// Says that the file has other models too, for those who were not asked.
std::string OthersText(const std::vector<core::ModelInFile>& models) {
    std::string names;
    for (std::size_t i = 1; i < models.size(); ++i) {
        names += (names.empty() ? "" : ", ") + models[i].name;
    }
    return "The file holds several models. This is " + models.front().name + ". Not shown: " + names + ".";
}

core::Result<core::Project> NewProject(const std::filesystem::path& path, const std::string& document) {
    std::error_code failed;
    if (spark::IsSparkFile(path) && std::filesystem::is_regular_file(path, failed)) {
        return spark::ReadSparkProject(path, document);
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

} // namespace

core::Result<core::Project> OpenProject(const std::filesystem::path& path, const std::optional<std::string>& document) {
    if (IsProjectFile(path)) {
        return core::LoadProject(path);
    }
    const auto models = document ? std::vector<core::ModelInFile>() : ModelsIn(path);
    const auto chosen = document.value_or(models.empty() ? std::string() : models.front().document);
    auto project = NewProject(path, chosen);
    if (project) {
        auto& source = project.value.model.source;
        if (!source) { // Only presentations name another file.
            std::error_code failed;
            source = core::ModelSource{std::filesystem::absolute(path, failed), {}, chosen};
        }
        source->sha256 = core::Sha256Of(source->file);
        if (models.size() > 1) {
            project.value.model.warnings.push_back(OthersText(models));
        }
    }
    return project;
}

} // namespace instructor::cad
