#pragma once

#include "spark3d/kernel/kernel_types.hpp"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace instructor::core {

using Shape = spark3d::kernel::Shape;
using Vec3 = spark3d::kernel::Vec3;

/// As a screen shows it (sRGB), from 0 to 1.
struct Color {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;

    friend bool operator==(const Color&, const Color&) = default;
};

/// A part, or an assembly when it has children.
struct Node {
    /// Names the node in saved instructions, so it must be the same each time the model is opened.
    /// In a SPARK file it is the name of the body there, such as "body_3". Elsewhere it is the path of
    /// names from the root, such as "Pump/Shaft". A node inside another one always starts with its path.
    std::string id;
    std::string name;
    Shape shape; // In the place where it is in the model. Null for an assembly
    std::optional<Color> color;
    std::vector<Node> children;

    [[nodiscard]] bool IsAssembly() const noexcept { return !children.empty(); }

    /// Quick: shapes are only equal when they are the same one in memory.
    friend bool operator==(const Node&, const Node&) = default;
};

/// The file that a model was read from. docs/model_link.md describes the link.
struct ModelSource {
    std::filesystem::path file; // Where it is on this computer. It can be gone
    std::string sha256{};       // Of its bytes when the model was read from it. Empty when nobody knows
    std::string document{};     // Which model of a file with several, as in ModelInFile. Empty for the main one

    friend bool operator==(const ModelSource&, const ModelSource&) = default;
};

/// One of the models in a file that holds several, such as a layout and the assembly that was made from it.
struct ModelInFile {
    std::string document; // Names it in the file. Empty for the main one
    std::string name;     // For the user
    bool isAssembly = false;
};

/// A 3D model that is open. Lengths are in millimeters.
struct Model {
    std::string name;
    std::filesystem::path file;
    std::vector<Node> roots;
    std::vector<std::string> warnings; // Sentences for the user about what could not be shown
    std::vector<std::string> notShown; // The names of parts that the file places, but that have no shape here. Saved in projects
    std::set<std::string> fixtures{};  // The IDs of parts and assemblies that only hold the product. Saved in projects. See fixtures.hpp
    std::map<std::string, std::string> chosenNames{}; // Of nodes that the author renamed, by their IDs. Saved in projects
    std::optional<ModelSource> source{}; // Nothing without a link to a file. Saved in projects as a path from there

    friend bool operator==(const Model&, const Model&) = default; // As for nodes
};

/// The names of the parts that are missing in the model, such as "Shaft, Seal and 2 more". Empty when none are.
[[nodiscard]] std::string NotShownNames(const Model& model);

/// Tells everyone who builds from the model that parts are missing in it. Empty when none are.
[[nodiscard]] std::string NotShownText(const Model& model);

/// Calls `visit` for every node, each parent before its children.
void ForEachNode(const Model& model, const std::function<void(const Node&)>& visit);

/// Every part that has a shape, in the order of the tree. The pointers are into `model`.
[[nodiscard]] std::vector<const Node*> PartsOf(const Model& model);
std::vector<const Node*> PartsOf(Model&& model) = delete;

/// Null when there is no such node.
[[nodiscard]] const Node* FindNode(const Model& model, std::string_view id);

/// Gives a node another name for people. Its ID stays, because the steps know it by that. The name also stays when a newer
/// model is taken over. False when there is no such node, or no name.
bool Rename(Model& model, const std::string& id, const std::string& name);

/// Gives every node an ID from the path of names. Of several with the same name beside each other, the
/// second gets "#2" at the end, and so on.
void AssignIdsFromNames(Model& model);

} // namespace instructor::core
