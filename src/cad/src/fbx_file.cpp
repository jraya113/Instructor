#include "fbx_file.hpp"

#include "spark3d/kernel/mesh_shape.hpp"

#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/material.h>
#include <assimp/metadata.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace instructor::cad {

namespace {

using spark3d::kernel::Triangles;

std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

/// How many centimeters a length of 1 in the file is. Assimp 6.0.6 turns the axes, but forgets the unit: it stores it as
/// a float and looks for a double. The test KnowsOtherUnitsAndAxes fails when a newer version scales by itself.
float UnitOf(const aiScene& scene) {
    float unit = 1.0F;
    if (scene.mMetaData) {
        scene.mMetaData->Get("UnitScaleFactor", unit);
    }
    return unit > 0.0F ? unit : 1.0F;
}

/// From centimeters with Y up
core::Vec3 InMillimetersWithZUp(const aiVector3D& point) {
    constexpr double kMillimeters = 10.0;
    return {point.x * kMillimeters, -point.z * kMillimeters, point.y * kMillimeters};
}

void Append(Triangles& all, const aiMesh& mesh, const aiMatrix4x4& place) {
    const auto first = static_cast<std::uint32_t>(all.points.size());
    for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
        all.points.push_back(InMillimetersWithZUp(place * mesh.mVertices[i]));
    }
    const bool isMirrored = place.Determinant() < 0; // The corners would run the wrong way around.
    for (unsigned i = 0; i < mesh.mNumFaces; ++i) {
        const aiFace& face = mesh.mFaces[i];
        if (face.mNumIndices == 3) { // Others are points and lines.
            const auto a = first + face.mIndices[0];
            const auto b = first + face.mIndices[1];
            const auto c = first + face.mIndices[2];
            all.corners.push_back(isMirrored ? std::array{a, c, b} : std::array{a, b, c});
        }
    }
}

std::optional<core::Color> ColorOf(const aiScene& scene, const aiMesh& mesh) {
    aiColor3D color;
    if (mesh.mMaterialIndex >= scene.mNumMaterials || scene.mMaterials[mesh.mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE, color) != aiReturn_SUCCESS) {
        return std::nullopt;
    }
    const auto part = [](float value) { return std::clamp(static_cast<double>(value), 0.0, 1.0); };
    return core::Color{part(color.r), part(color.g), part(color.b)};
}

/// Empty when there is nothing to show in it. `model` gets the warnings.
core::Node NodeFrom(const aiScene& scene, const aiNode& from, const aiMatrix4x4& above, core::Model& model) {
    const aiMatrix4x4 place = above * from.mTransformation;
    core::Node node;
    node.name = from.mName.length > 0 ? from.mName.C_Str() : "Part";
    for (unsigned i = 0; i < from.mNumChildren; ++i) {
        core::Node child = NodeFrom(scene, *from.mChildren[i], place, model);
        if (!child.shape.IsNull() || child.IsAssembly()) {
            node.children.push_back(std::move(child));
        }
    }
    Triangles triangles;
    for (unsigned i = 0; i < from.mNumMeshes; ++i) { // One for each material
        Append(triangles, *scene.mMeshes[from.mMeshes[i]], place);
    }
    if (triangles.corners.empty()) {
        return node;
    }
    auto shape = spark3d::kernel::MakeMeshShape(spark3d::kernel::JoinCorners(triangles));
    if (!shape) {
        model.warnings.push_back(node.name + " cannot be shown. " + shape.error);
        model.notShown.push_back(node.name);
        return node;
    }
    core::Node part;
    part.name = node.name;
    part.shape = std::move(shape.value);
    part.color = ColorOf(scene, *scene.mMeshes[from.mMeshes[0]]);
    if (!node.IsAssembly()) {
        return part;
    }
    node.children.insert(node.children.begin(), std::move(part)); // Only the ends of the tree have shapes.
    return node;
}

} // namespace

bool IsFbxFile(const std::filesystem::path& path) {
    std::string ending = Utf8(path.extension());
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ending == ".fbx";
}

core::Result<core::Model> ReadFbxFile(const std::filesystem::path& path) {
    using Out = core::Result<core::Model>;
    const std::string file = Utf8(path.filename());
    Assimp::Importer importer;
    importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false); // They would become nodes of their own.
    const aiScene* scene = importer.ReadFile(Utf8(path), aiProcess_Triangulate);
    if (!scene || !scene->mRootNode) {
        return Out::Failure("The file " + file + " cannot be read. It may be damaged, or too old.");
    }
    core::Model model;
    model.name = Utf8(path.stem());
    model.file = path;
    aiMatrix4x4 inCentimeters;
    aiMatrix4x4::Scaling(aiVector3D(UnitOf(*scene)), inCentimeters);
    core::Node root = NodeFrom(*scene, *scene->mRootNode, inCentimeters, model);
    if (root.IsAssembly()) {
        model.roots = std::move(root.children); // The file always has a root, which nobody made.
    } else if (!root.shape.IsNull()) {
        root.name = model.name;
        model.roots.push_back(std::move(root));
    }
    if (model.roots.empty()) {
        return Out::Failure("The file " + file + " has no parts.");
    }
    return Out::Success(std::move(model));
}

} // namespace instructor::cad
