// Makes small Spark3D files for the tests.
#pragma once

#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/package/documents.hpp"
#include "spark3d/package/package.hpp"
#include "test_files.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace instructor::test {

using nlohmann::json;
using spark3d::kernel::KernelAdapter;
namespace package = spark3d::package;

inline std::string Brep(const instructor::core::Shape& shape) {
    const auto text = KernelAdapter::SerializeBrep(shape);
    EXPECT_TRUE(text) << text.error;
    return text.value;
}

inline json Feature(const std::string& type, const std::string& name, const std::string& body) {
    return {{"id", "feature_" + body}, {"type", type}, {"name", name}, {"outputBody", body}, {"suppressed", false}};
}

inline json Imported(const std::string& name, const std::string& body, const instructor::core::Shape& shape) {
    json feature = Feature("ImportedBody", name, body);
    feature["brep"] = Brep(shape);
    return feature;
}

inline json Component(const std::string& name, const std::string& body, const std::string& link, const spark3d::kernel::Vec3& at) {
    json feature = Feature("Component", name, body);
    feature["component"] = link;
    feature["plane"] = {{"origin", {at.x, at.y, at.z}}, {"normal", {0.0, 0.0, 1.0}}, {"xDir", {1.0, 0.0, 0.0}}};
    return feature;
}

/// Takes a vector, because JSON for Modern C++ reads a list with one entry in braces as that entry.
inline json DocumentWith(const std::vector<json>& features) {
    return {{"format", "SPARK3D document"}, {"version", 3}, {"features", features}};
}

inline package::Entry DocumentEntry(const json& document) {
    return {std::string(package::kDocumentEntry), document.dump(1), 3};
}

inline void Save(const std::filesystem::path& address, package::Kind kind, const std::vector<package::Entry>& entries) {
    const auto problem = package::SaveAt(address, kind, entries);
    ASSERT_EQ(problem, "");
}

inline std::string HashOf(const json& features) { // As FILE_FORMAT.md describes it
    std::uint64_t hash = 0xcbf29ce484222325U;
    for (const char c : features.dump()) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001b3U;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(hash));
    return text;
}

/// A part whose one feature Spark Assembler cannot compute, with its finished body
inline std::vector<package::Entry> PartWithFinishedBody(const std::string& history = {}) {
    const json features = json::array({Feature("ExtrudeSketch", "Extrusion1", "body_1")});
    json document = DocumentWith(features.get<std::vector<json>>());
    document["records"] = {{"browser", {{"bodyNames", {{"body_1", "Shaft"}}}, {"bodyColors", {{"body_1", {0.0, 1.0, 0.0}}}}}}};
    const json shapes{{"version", 2},
                      {"history", history.empty() ? HashOf(features) : history},
                      {"bodies", json::array({{{"id", "body_1"}, {"name", "Solid1"}, {"file", "shapes/1.brep"}}})}};
    return {DocumentEntry(document), {std::string(package::kShapesEntry), shapes.dump(), 2}, {"shapes/1.brep", Brep(Box(10, 10, 50)), 0}};
}

} // namespace instructor::test
