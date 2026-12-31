#include "instructor/spark/spark_model.hpp"

#include "presentation_steps.hpp"
#include "spark3d/generators/library.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/shape_placement.hpp"
#include "spark3d/package/documents.hpp"
#include "spark3d/package/file_names.hpp"
#include "spark3d/package/json_texts.hpp"
#include "spark3d/package/linked_file.hpp"
#include "spark3d/package/package.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

// The format is described in third_party/spark3d/package/FILE_FORMAT.md.
namespace instructor::spark {

namespace {

using core::Model;
using core::Node;
using core::Shape;
using nlohmann::json;
namespace generators = spark3d::generators;
namespace kernel = spark3d::kernel;
namespace package = spark3d::package;

constexpr int kNewestDocument = 3;
constexpr int kNewestPresentation = 2;
constexpr int kNewestShapes = 2;
constexpr std::size_t kDeepestAssembly = 32;

/// A problem that ends the reading. The text is for the user.
struct ReadError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path PathFrom(std::string_view utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

/// Where a document is: in a file on the disk, or in a copy of one that lies inside another file.
struct Source {
    std::filesystem::path file; // For a copy, the file that it is a copy of
    std::string inside;         // Such as "parts/Shaft". Empty for the main document
    std::shared_ptr<const std::string> copy;

    [[nodiscard]] std::string Key() const { return (copy ? "copy:" : "file:") + Utf8(file) + "#" + inside; }
};

std::string ReadBytes(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        throw ReadError("The file " + Utf8(file.filename()) + " cannot be opened.");
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// One document, with the entries that belong to it.
struct Document {
    Source source;
    json text;
    std::optional<package::Reader> entries; // None for an old document, which is only text
    std::optional<package::Reader> file;    // The whole file around it
    bool isPresentation = false;
};

json ParseText(const std::string& text, const std::string& name) {
    json parsed = package::IsTooDeep(text) ? json() : json::parse(text, nullptr, false);
    if (!parsed.is_object()) {
        throw ReadError("The file " + name + " is damaged.");
    }
    return parsed;
}

void CheckVersion(const json& text, int newest, const std::string& name) {
    const auto version = text.find("version");
    if (version == text.end() || !version->is_number_integer()) {
        throw ReadError("The file " + name + " is damaged.");
    }
    if (version->get<std::int64_t>() > newest) {
        throw ReadError("The file " + name + " was saved by a newer version of Spark3D than Instructor can read.");
    }
}

Document OpenDocument(Source source) {
    const std::string name = Utf8(source.file.filename());
    Document out;
    std::string problem;
    if (source.copy) {
        out.file = package::Reader::Open(*source.copy, &problem);
    } else if (package::OwnFileOf(name) == package::OwnFile::None) {
        throw ReadError(name + " is not a Spark3D file.");
    } else {
        out.file = package::Reader::OpenFile(source.file, &problem);
    }

    std::string text;
    if (out.file) {
        out.entries = source.inside.empty() ? *out.file : out.file->In(source.inside);
        if (out.entries->Has(package::kDrawingEntry)) {
            throw ReadError(name + " is a drawing. Open the part, assembly or presentation that it shows.");
        }
        out.isPresentation = out.entries->Has(package::kPresentationEntry);
        const auto entry = out.entries->Read(out.isPresentation ? package::kPresentationEntry : package::kDocumentEntry);
        if (!entry) {
            throw ReadError("The file " + name + " is damaged, or a part in it is missing.");
        }
        text = *entry;
    } else {
        // Before Spark3D had packages, the file was the text itself.
        const std::string bytes = source.copy ? *source.copy : ReadBytes(source.file);
        if (package::IsPackage(bytes)) {
            throw ReadError("The file " + name + " cannot be read. " + problem);
        }
        text = bytes;
    }
    out.text = ParseText(text, name);
    const auto format = out.text.value("format", json());
    if (format == "SPARK3D presentation") {
        out.isPresentation = true;
    } else if (format != "SPARK3D document") {
        throw ReadError("The file " + name + " is not a part, an assembly or a presentation of Spark3D.");
    }
    CheckVersion(out.text, out.isPresentation ? kNewestPresentation : kNewestDocument, name);
    out.source = std::move(source);
    return out;
}

/// Finds the document that `link` names in `from`. Throws when it may not or cannot be opened.
Source FollowLink(const Document& from, const std::string& link, const std::string& content = {}) {
    if (link.starts_with('#')) { // In the same file
        return {from.source.file, link.substr(1), from.source.copy};
    }
    // The copy is what the assembly was made with, also when the part has changed since.
    if (!content.empty() && from.file) {
        if (auto copy = from.file->Read("linked/" + content + ".SPARK")) {
            return {PathFrom(link), {}, std::make_shared<const std::string>(std::move(*copy))};
        }
    }
    // Windows would sign in to that computer by itself, which a file from someone else must not cause.
    if (const auto server = package::ServerOf(link); !server.empty() && server != package::ServerOf(Utf8(from.source.file))) {
        throw ReadError("It is on another computer (" + server + ").");
    }
    const auto place = package::PlaceOf(from.source.file.parent_path() / PathFrom(link));
    auto file = package::PresentFile(place.file);
    std::error_code failed;
    if (!std::filesystem::is_regular_file(file, failed)) {
        throw ReadError("The file " + Utf8(file.filename()) + " is missing.");
    }
    return {std::move(file), place.inside, nullptr};
}

/// Names and colors that the user gave to bodies in Spark3D
struct Looks {
    std::map<std::string, std::string> names;
    std::map<std::string, core::Color> colors;
};

Looks LooksOf(const json& document) {
    Looks looks;
    const auto records = document.find("records");
    if (records == document.end() || !records->is_object()) {
        return looks;
    }
    json browser = records->value("browser", json());
    if (browser.is_string()) { // As versions 1 and 2 have it
        browser = json::parse(browser.get<std::string>(), nullptr, false);
    }
    if (!browser.is_object()) {
        return looks;
    }
    // The looks change nothing about the shape, so damaged ones are left out.
    if (const auto names = browser.find("bodyNames"); names != browser.end() && names->is_object()) {
        for (const auto& [body, name] : names->items()) {
            if (name.is_string()) {
                looks.names[body] = name.get<std::string>();
            }
        }
    }
    if (const auto colors = browser.find("bodyColors"); colors != browser.end() && colors->is_object()) {
        for (const auto& [body, color] : colors->items()) {
            if (color.is_array() && color.size() == 3 && std::all_of(color.begin(), color.end(), [](const json& v) { return v.is_number(); })) {
                looks.colors[body] = {color[0].get<double>(), color[1].get<double>(), color[2].get<double>()};
            }
        }
    }
    return looks;
}

/// Stands for the features that finished bodies were made from. See "The finished bodies" in FILE_FORMAT.md.
std::string HistoryOf(const json& features) {
    std::uint64_t hash = 0xcbf29ce484222325U;
    for (const char c : features.dump()) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001b3U;
    }
    std::array<char, 17> text{};
    std::snprintf(text.data(), text.size(), "%016llx", static_cast<unsigned long long>(hash));
    return text.data();
}

kernel::Vec3 VectorFrom(const json& j) {
    return {j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>()};
}

kernel::Plane3 FrameFrom(const json& plane) {
    return {VectorFrom(plane.at("origin")), VectorFrom(plane.at("normal")), VectorFrom(plane.at("xDir"))};
}

bool IsActive(const json& feature) {
    return !feature.value("suppressed", false) && !feature.value("rolledBack", false);
}

/// These place parts or help to draw, and make no body of their own.
bool MakesNoBody(const std::string& type) {
    static const std::set<std::string> kTypes{"Constraint", "Decal", "DerivedParameters", "Joint", "JointOrigin", "Mate",
                                              "Sketch", "Sketch3D", "WorkAxis", "WorkPlane", "WorkPoint"};
    return kTypes.contains(type);
}

class ModelReader {
public:
    [[nodiscard]] std::vector<Node> Read(const Source& source) { return NodesOf(source); }
    [[nodiscard]] std::vector<std::string> TakeWarnings() { return std::move(warnings_); }
    [[nodiscard]] std::vector<std::string> TakeNotShown() { return std::move(notShown_); }

private:
    /// The bodies of a document, around its own origin. A document that is used many times is read once.
    std::vector<Node> NodesOf(const Source& source) {
        const std::string key = source.Key();
        if (const auto known = read_.find(key); known != read_.end()) {
            return known->second;
        }
        if (std::find(open_.begin(), open_.end(), key) != open_.end() || open_.size() >= kDeepestAssembly) {
            throw ReadError("The assembly contains itself.");
        }
        open_.push_back(key);
        auto nodes = ReadNodes(OpenDocument(source));
        open_.pop_back();
        read_.emplace(key, nodes);
        return nodes;
    }

    std::vector<Node> ReadNodes(const Document& document) {
        const std::string name = NameOf(document.source);
        if (document.isPresentation) {
            throw ReadError(name + " is a presentation.");
        }
        const auto features = document.text.find("features");
        if (features == document.text.end() || !features->is_array()) {
            throw ReadError("The file " + name + " is damaged.");
        }
        if (const auto versions = document.text.find("configurations"); versions != document.text.end()) {
            shownVersions_[document.source.Key()] = versions->at("active").get<std::string>();
        }
        const Looks looks = LooksOf(document.text);
        if (auto finished = FinishedBodies(document, *features, looks); !finished.empty()) {
            return finished;
        }

        std::vector<Node> nodes;
        int notShown = 0;
        for (const auto& feature : *features) {
            const auto type = feature.at("type").get<std::string>();
            if (!IsActive(feature) || MakesNoBody(type)) {
                continue;
            }
            if (type == "Component") {
                AddComponent(document, feature, looks, nodes);
            } else if (type == "ImportedBody" && feature.contains("brep")) {
                AddImported(feature, looks, nodes);
            } else {
                ++notShown;
            }
        }
        if (notShown > 0) {
            Warn(name + " has " + std::to_string(notShown) + (notShown == 1 ? " feature" : " features") +
                 " without a finished shape in the file. A part shows them after you save it again in Spark3D. "
                 "For patterns and cuts in an assembly, export the assembly as STEP.");
            notShown_.push_back(name + " (" + std::to_string(notShown) + (notShown == 1 ? " feature)" : " features)"));
        }
        return nodes;
    }

    std::vector<Node> FinishedBodies(const Document& document, const json& features, const Looks& looks) {
        if (!document.entries || !document.entries->Has(package::kShapesEntry)) {
            return {};
        }
        const auto text = document.entries->Read(package::kShapesEntry);
        const json shapes = text && !package::IsTooDeep(*text) ? json::parse(*text, nullptr, false) : json();
        if (!shapes.is_object() || shapes.value("version", json()) > json(kNewestShapes) || shapes.value("history", json()) != HistoryOf(features)) {
            return {}; // Of another state of the document. The caller says what is missing.
        }
        std::vector<Node> nodes;
        for (const auto& body : shapes.at("bodies")) {
            const auto brep = document.entries->Read(body.at("file").get<std::string>());
            const auto shape = brep ? kernel::KernelAdapter::DeserializeBrep(*brep) : kernel::Result<Shape>::Failure({});
            if (!shape) {
                return {};
            }
            nodes.push_back(MakeNode(body.at("id").get<std::string>(), body.at("name").get<std::string>(), shape.value, looks));
        }
        return nodes;
    }

    void AddImported(const json& feature, const Looks& looks, std::vector<Node>& nodes) {
        const auto name = feature.at("name").get<std::string>();
        const auto shape = kernel::KernelAdapter::DeserializeBrep(feature.at("brep").get_ref<const std::string&>());
        if (shape) {
            nodes.push_back(MakeNode(feature.at("outputBody").get<std::string>(), name, shape.value, looks));
        } else {
            Warn("The shape of " + name + " is damaged, so it is not shown.");
            notShown_.push_back(name);
        }
    }

    void AddComponent(const Document& document, const json& feature, const Looks& looks, std::vector<Node>& nodes) {
        const auto name = feature.at("name").get<std::string>();
        const auto link = feature.value("component", std::string());
        try {
            auto inner = generators::IsLibraryKey(link) ? LibraryPart(link) : PlacedPart(document, feature, link);
            const auto place = FrameFrom(feature.at("plane"));
            Node node = MakeNode(feature.at("outputBody").get<std::string>(), name, {}, looks);
            for (auto& child : inner) {
                Place(child, place, node.id + "/");
            }
            if (inner.size() == 1 && !inner.front().IsAssembly()) { // A plain part
                node.shape = inner.front().shape;
                node.color = node.color ? node.color : inner.front().color;
            } else {
                node.children = std::move(inner);
            }
            if (!node.shape.IsNull() || node.IsAssembly()) {
                nodes.push_back(std::move(node));
            }
        } catch (const ReadError& problem) {
            open_.resize(std::min(open_.size(), DepthOf(document)));
            Warn(name + " is not shown. " + problem.what());
            const auto version = feature.value("configuration", std::string());
            notShown_.push_back(version.empty() ? name : name + " (version " + version + ")");
        }
    }

    /// The bodies of the part that a component places. A part can have versions, and its file has only the shape of one.
    std::vector<Node> PlacedPart(const Document& document, const json& feature, const std::string& link) {
        const auto source = FollowLink(document, link, feature.value("componentContent", std::string()));
        auto nodes = NodesOf(source);
        const auto version = feature.value("configuration", std::string());
        if (!version.empty() && version != shownVersions_[source.Key()]) {
            throw ReadError("It is placed in the version " + version + ", and its file has the shape of another one. Export the assembly as STEP.");
        }
        return nodes;
    }

    /// A screw, a bearing or another standard part. Files only name them, and their shape is made from tables.
    std::vector<Node> LibraryPart(const std::string& key) {
        if (const auto known = read_.find(key); known != read_.end()) {
            return known->second;
        }
        const auto item = generators::ReadLibraryKey(key);
        const auto shape = item ? generators::MakeLibraryPart(*item) : kernel::Result<Shape>::Failure({});
        if (!shape) {
            throw ReadError("It is a standard part that this version of Instructor does not know. " + shape.error);
        }
        std::vector<Node> nodes{Node{"body_1", generators::LibraryPartName(*item), shape.value, std::nullopt, {}}};
        read_.emplace(key, nodes);
        return nodes;
    }

    [[nodiscard]] std::size_t DepthOf(const Document& document) const {
        const auto at = std::find(open_.begin(), open_.end(), document.source.Key());
        return static_cast<std::size_t>(std::distance(open_.begin(), at)) + 1;
    }

    static void Place(Node& node, const kernel::Plane3& place, const std::string& parent) {
        node.id = parent + node.id;
        if (!node.shape.IsNull()) {
            const auto placed = kernel::PlaceCopy(node.shape, place);
            if (!placed) {
                throw ReadError(placed.error);
            }
            node.shape = placed.value;
        }
        for (auto& child : node.children) {
            Place(child, place, parent);
        }
    }

    static Node MakeNode(std::string id, std::string name, Shape shape, const Looks& looks) {
        Node node{std::move(id), std::move(name), std::move(shape), std::nullopt, {}};
        if (const auto chosen = looks.names.find(node.id); chosen != looks.names.end() && !chosen->second.empty()) {
            node.name = chosen->second;
        }
        if (const auto color = looks.colors.find(node.id); color != looks.colors.end()) {
            node.color = color->second;
        }
        return node;
    }

    static std::string NameOf(const Source& source) {
        return source.inside.empty() ? Utf8(source.file.stem()) : source.inside.substr(source.inside.rfind('/') + 1);
    }

    void Warn(std::string text) {
        if (std::find(warnings_.begin(), warnings_.end(), text) == warnings_.end()) {
            warnings_.push_back(std::move(text));
        }
    }

    std::map<std::string, std::vector<Node>> read_;
    std::map<std::string, std::string> shownVersions_; // Of the parts that have several
    std::vector<std::string> open_; // From the outer assembly to the document being read
    std::vector<std::string> warnings_;
    std::vector<std::string> notShown_; // As in core::Model
};

} // namespace

bool IsSparkFile(const std::filesystem::path& path) {
    return package::OwnFileOf(Utf8(path.filename())) != package::OwnFile::None;
}

core::Result<core::Project> ReadSparkProject(const std::filesystem::path& path) {
    using Out = core::Result<core::Project>;
    try {
        Source source{std::filesystem::absolute(path), {}, nullptr};
        const auto document = OpenDocument(source);
        if (document.isPresentation) {
            source = FollowLink(document, document.text.at("model").get<std::string>());
        }
        ModelReader reader;
        core::Project project;
        auto& model = project.model;
        model.name = Utf8(path.stem());
        model.file = path;
        model.roots = reader.Read(source);
        model.warnings = reader.TakeWarnings();
        model.notShown = reader.TakeNotShown();
        if (model.roots.empty()) {
            return Out::Failure(model.warnings.empty() ? "The file has no bodies to show." : model.warnings.front());
        }
        project.title = model.name;
        if (document.isPresentation) {
            AddSteps(document.text, project);
        }
        return Out::Success(std::move(project));
    } catch (const ReadError& problem) {
        return Out::Failure(problem.what());
    } catch (const std::exception&) { // Values of the wrong type, or no memory
        return Out::Failure("The file " + Utf8(path.filename()) + " is damaged.");
    }
}

core::Result<Model> ReadSparkModel(const std::filesystem::path& path) {
    auto project = ReadSparkProject(path);
    return project ? core::Result<Model>::Success(std::move(project.value.model)) : core::Result<Model>::Failure(std::move(project.error));
}

} // namespace instructor::spark
