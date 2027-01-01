#include "instructor/spark/spark_model.hpp"

#include "copies.hpp"
#include "documents.hpp"
#include "presentation_steps.hpp"
#include "spark3d/generators/library.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/shape_placement.hpp"
#include "spark3d/package/documents.hpp"
#include "spark3d/package/file_names.hpp"
#include "stored_shapes.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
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

constexpr std::size_t kDeepestAssembly = 32;
constexpr const char* kSaveAgain = "save it again in Spark3D v0.8.0-review.14 or newer, or export it as STEP.";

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
        const auto stored = ReadStoredShapes(document);
        std::vector<Node> nodes;
        if (stored && !stored->parts && !stored->bodies.empty()) {
            AddStored(*stored, *features, looks, nodes);
            return nodes;
        }
        const bool counts = stored && stored->parts && HasTheParts(document, *stored->parts);
        int notShown = 0;
        std::vector<const json*> patterns;
        for (const auto& feature : *features) {
            const auto type = feature.at("type").get<std::string>();
            if (!IsActive(feature) || MakesNoBody(type)) {
                continue;
            }
            const auto body = feature.value("outputBody", std::string());
            if (counts && stored->Changes(body)) {
                // Keeps the place in the list. AddStored fills it, and what the assembly used up stays empty.
                nodes.push_back({body, {}, {}, type == "Component" ? ColorOfPart(document, feature) : std::nullopt, {}});
            } else if (type == "Component") {
                AddComponent(document, feature, looks, nodes);
            } else if (type == "ImportedBody" && feature.contains("brep")) {
                AddImported(feature, looks, nodes);
            } else if (!counts && PlacesCopies(feature)) {
                patterns.push_back(&feature); // After all parts, because the copies get the numbers after theirs
            } else {
                ++notShown;
            }
        }
        for (const auto* pattern : patterns) {
            notShown += AddCopies(*pattern, looks, nodes) ? 0 : 1;
        }
        if (counts) {
            AddStored(*stored, *features, looks, nodes);
            NameMirrored(*features, looks.names, nodes);
        } else if (notShown > 0) {
            Warn(name + " has " + std::to_string(notShown) + (notShown == 1 ? " feature" : " features") +
                 " without a finished shape that fits its parts. To show them, " + kSaveAgain);
            notShown_.push_back(name + " (" + std::to_string(notShown) + (notShown == 1 ? " feature)" : " features)"));
        }
        return nodes;
    }

    /// True when each part that is about to be shown has the content that the stored bodies were made from.
    bool HasTheParts(const Document& document, const std::map<std::string, std::string>& contents) {
        const auto& features = document.text.at("features");
        return std::all_of(features.begin(), features.end(), [&](const json& feature) {
            if (!IsLinkedComponent(feature)) {
                return true;
            }
            const auto content = contents.find(feature.at("component").get<std::string>());
            return content != contents.end() && Shows(document, feature, &content->second);
        });
    }

    /// True when the part of a component and all linked parts in it are those that the assembly was saved with. A part that
    /// cannot be read is not shown, so it cannot be a wrong one either. `content` is null when it was compared already.
    bool Shows(const Document& from, const json& component, const std::string* content) {
        try {
            const auto source = FollowLink(from, component.at("component").get<std::string>(), component.value("componentContent", std::string()));
            return (!content || ContentOf(from, component, source) == *content) && HasItsLinkedParts(source);
        } catch (const ReadError&) {
            return true;
        }
    }

    bool HasItsLinkedParts(const Source& source) {
        const auto [known, isNew] = hasItsParts_.emplace(source.Key(), true); // Known at once, which ends a circle
        if (!isNew) {
            return known->second;
        }
        const auto document = OpenDocument(source);
        const auto features = document.text.value("features", json::array());
        const bool all = std::all_of(features.begin(), features.end(), [&](const json& feature) {
            if (!IsLinkedComponent(feature)) {
                return true;
            }
            // The content of a document covers the parts in its own file.
            const auto content = feature.value("componentContent", std::string());
            return Shows(document, feature, feature.at("component").get_ref<const std::string&>().starts_with('#') ? nullptr : &content);
        });
        hasItsParts_[source.Key()] = all;
        return all;
    }

    static bool IsLinkedComponent(const json& feature) {
        return IsActive(feature) && feature.at("type") == "Component" && !generators::IsLibraryKey(feature.value("component", std::string()));
    }

    /// Puts the stored bodies in the place of those with the same ID, or behind the others. Leaves out empty nodes.
    void AddStored(const StoredShapes& stored, const json& features, const Looks& looks, std::vector<Node>& nodes) {
        const auto find = [&nodes](const std::string& id) {
            return std::find_if(nodes.begin(), nodes.end(), [&id](const Node& node) { return node.id == id; });
        };
        for (const auto& body : stored.bodies) {
            Node node = MakeNode(body.id, body.name, body.shape, looks);
            if (!body.copyOf.empty()) {
                const auto original = find(body.copyOf);
                if (original == nodes.end() || IsEmpty(*original)) {
                    Warn(node.name + " is not shown, because it is a copy of a part that is missing.");
                    notShown_.push_back(node.name);
                    continue;
                }
                if (!looks.names.contains(body.id) && !IsNamedAfterPart(features, body.id, body.name)) {
                    node.name = NameOfCopy(nodes, *original);
                }
                MakeCopy(*original, body.place, node);
            }
            if (const auto place = find(body.id); place != nodes.end()) {
                node.color = node.color ? node.color : place->color;
                *place = std::move(node);
            } else {
                nodes.push_back(std::move(node));
            }
        }
        std::erase_if(nodes, IsEmpty);
    }

    /// Places the copies of a pattern, with the IDs that Spark3D gives them. False when the repeated part is not shown.
    static bool AddCopies(const json& pattern, const Looks& looks, std::vector<Node>& nodes) {
        const auto target = pattern.at("targetBody").get<std::string>();
        const auto found = std::find_if(nodes.begin(), nodes.end(), [&target](const Node& node) { return node.id == target; });
        if (found == nodes.end()) {
            return false;
        }
        const Node original = *found; // The list grows below.
        const auto& frames = pattern.at("frames");
        for (std::size_t i = 0; i < frames.size(); ++i) {
            const auto id = pattern.at("id").get<std::string>() + "_copy" + std::to_string(i + 1);
            Node copy = MakeNode(id, NameOfCopy(nodes, original), {}, looks);
            MakeCopy(original, PlaceFrom({{"origin", frames[i].at(0)}, {"normal", frames[i].at(1)}, {"xDir", frames[i].at(2)}}), copy);
            nodes.push_back(std::move(copy));
        }
        return true;
    }

    static bool IsEmpty(const Node& node) { return node.shape.IsNull() && !node.IsAssembly(); }

    /// Gives `copy`, which has its ID and name already, the shape and the parts of `original` in another place.
    static void MakeCopy(const Node& original, const kernel::Plane3& place, Node& copy) {
        copy.shape = original.shape;
        copy.color = copy.color ? copy.color : original.color;
        copy.children = original.children;
        for (auto& child : copy.children) {
            ReplaceStart(child, original.id.size(), copy.id);
        }
        Move(copy, place);
    }

    /// The color of a part whose shape comes from the assembly. Nothing when it has several bodies.
    static std::optional<core::Color> ColorOfPart(const Document& document, const json& component) {
        if (!IsLinkedComponent(component)) {
            return std::nullopt;
        }
        try {
            const auto part =
                OpenDocument(FollowLink(document, component.at("component").get<std::string>(), component.value("componentContent", std::string())));
            const auto shapes = ReadStoredShapes(part);
            const auto colors = LooksOf(part.text).colors;
            const auto color = shapes && shapes->bodies.size() == 1 ? colors.find(shapes->bodies.front().id) : colors.end();
            return color == colors.end() ? std::nullopt : std::optional(color->second);
        } catch (const ReadError&) {
            return std::nullopt;
        }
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
            const auto place = PlaceFrom(feature.at("plane"));
            Node node = MakeNode(feature.at("outputBody").get<std::string>(), name, {}, looks);
            for (auto& child : inner) {
                ReplaceStart(child, 0, node.id + "/");
                Move(child, place);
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
            throw ReadError("It is placed in the version " + version + ", and its file has the shape of another one. Open the assembly, and " + kSaveAgain);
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
            throw ReadError("It is a standard part that this version of Spark Assembler does not know. " + shape.error);
        }
        std::vector<Node> nodes{Node{"body_1", generators::LibraryPartName(*item), shape.value, std::nullopt, {}}};
        read_.emplace(key, nodes);
        return nodes;
    }

    [[nodiscard]] std::size_t DepthOf(const Document& document) const {
        const auto at = std::find(open_.begin(), open_.end(), document.source.Key());
        return static_cast<std::size_t>(std::distance(open_.begin(), at)) + 1;
    }

    /// Puts `start` in the place of the first letters of all IDs in the node.
    static void ReplaceStart(Node& node, std::size_t letters, const std::string& start) {
        node.id.replace(0, letters, start);
        for (auto& child : node.children) {
            ReplaceStart(child, letters, start);
        }
    }

    static void Move(Node& node, const kernel::Plane3& place) {
        if (!node.shape.IsNull()) {
            const auto placed = kernel::PlaceCopy(node.shape, place);
            if (!placed) {
                throw ReadError(placed.error);
            }
            node.shape = placed.value;
        }
        for (auto& child : node.children) {
            Move(child, place);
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
    std::map<std::string, bool> hasItsParts_;          // As HasItsLinkedParts, by the key of the document
    std::vector<std::string> open_; // From the outer assembly to the document being read
    std::vector<std::string> warnings_;
    std::vector<std::string> notShown_; // As in core::Model
};

/// Adds the steps of a presentation that lies in the file of the model that it shows. The first one with steps counts.
/// A damaged one does not keep the model from opening.
void AddStepsFromSameFile(const Document& model, core::Project& project) {
    if (!model.file) {
        return; // An old file, which is only one text
    }
    std::string used;
    for (const auto& each : package::DocumentsIn(*model.file)) {
        if (each.kind != package::Kind::Presentation) {
            continue;
        }
        const auto leaveOut = [&](const std::string& why) {
            project.model.warnings.push_back("The steps of the presentation " + each.name + " are not used. " + why);
        };
        try {
            const auto presentation = OpenDocument({model.source.file, each.inside, nullptr});
            if (presentation.text.at("model") != "#" + model.source.inside || !HasSteps(presentation)) {
                continue;
            }
            if (!used.empty()) {
                leaveOut("The file has several presentations with steps, and those of " + used + " are shown.");
                continue;
            }
            auto withSteps = project; // Stays unused when the steps are damaged halfway
            AddSteps(presentation, withSteps);
            project = std::move(withSteps);
            used = each.name;
        } catch (const ReadError& problem) {
            leaveOut(problem.what());
        } catch (const json::exception&) {
            leaveOut("They are damaged.");
        }
    }
}

} // namespace

bool IsSparkFile(const std::filesystem::path& path) {
    return package::OwnFileOf(Utf8(path.filename())) != package::OwnFile::None;
}

core::Result<core::Project> ReadSparkProject(const std::filesystem::path& path, const std::string& inside) {
    using Out = core::Result<core::Project>;
    try {
        Source source{std::filesystem::absolute(path), inside, nullptr};
        const auto document = OpenDocument(source);
        if (document.isPresentation) {
            source = FollowLink(document, document.text.at("model").get<std::string>());
        }
        ModelReader reader;
        core::Project project;
        auto& model = project.model;
        model.name = Utf8(path.stem()) + (inside.empty() ? "" : " - " + inside.substr(inside.rfind('/') + 1));
        model.file = path;
        if (document.isPresentation && source.inside.empty()) {
            model.source = core::ModelSource{source.file}; // The assembly, which the presentation only shows
        }
        model.roots = reader.Read(source);
        model.warnings = reader.TakeWarnings();
        model.notShown = reader.TakeNotShown();
        if (model.roots.empty()) {
            return Out::Failure(model.warnings.empty() ? "The file has no bodies to show." : model.warnings.front());
        }
        project.title = model.name;
        if (document.isPresentation) {
            AddSteps(document, project);
        } else {
            AddStepsFromSameFile(document, project);
        }
        return Out::Success(std::move(project));
    } catch (const ReadError& problem) {
        return Out::Failure(problem.what());
    } catch (const std::exception&) { // Values of the wrong type, or no memory
        return Out::Failure("The file " + Utf8(path.filename()) + " is damaged.");
    }
}

core::Result<Model> ReadSparkModel(const std::filesystem::path& path, const std::string& inside) {
    auto project = ReadSparkProject(path, inside);
    return project ? core::Result<Model>::Success(std::move(project.value.model)) : core::Result<Model>::Failure(std::move(project.error));
}

} // namespace instructor::spark
