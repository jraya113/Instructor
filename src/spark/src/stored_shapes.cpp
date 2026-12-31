#include "stored_shapes.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/package/json_texts.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <utility>

namespace instructor::spark {

namespace {

using nlohmann::json;
namespace kernel = spark3d::kernel;
namespace package = spark3d::package;

constexpr int kNewestShapes = 3;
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

/// Nothing when its shape is missing or damaged
std::optional<StoredBody> BodyFrom(const json& item, const package::Reader& entries) {
    StoredBody body{item.at("id").get<std::string>(), item.at("name").get<std::string>(), {}, item.value("copyOf", std::string()), {}};
    if (!body.copyOf.empty()) {
        body.place = PlaceFrom(item.at("place"));
        return body;
    }
    const auto brep = entries.Read(item.at("file").get<std::string>());
    auto shape = brep ? kernel::KernelAdapter::DeserializeBrep(*brep) : kernel::Result<core::Shape>::Failure({});
    if (!shape) {
        return std::nullopt;
    }
    body.shape = std::move(shape.value);
    return body;
}

} // namespace

bool StoredShapes::Changes(std::string_view body) const {
    return std::any_of(removed.begin(), removed.end(), [&](const auto& id) { return id == body; }) ||
           std::any_of(bodies.begin(), bodies.end(), [&](const auto& stored) { return stored.id == body; });
}

std::optional<StoredShapes> ReadStoredShapes(const Document& document) try {
    if (!document.entries || !document.entries->Has(package::kShapesEntry)) {
        return std::nullopt;
    }
    const auto text = document.entries->Read(package::kShapesEntry);
    const json shapes = text && !package::IsTooDeep(*text) ? json::parse(*text, nullptr, false) : json();
    if (!shapes.is_object() || shapes.value("version", json()) > json(kNewestShapes) ||
        shapes.value("history", json()) != HistoryOf(document.text.at("features"))) {
        return std::nullopt;
    }
    StoredShapes stored;
    for (const auto& item : shapes.at("bodies")) {
        auto body = BodyFrom(item, *document.entries);
        if (!body) {
            return std::nullopt;
        }
        stored.bodies.push_back(std::move(*body));
    }
    if (shapes.contains("parts")) {
        stored.parts = shapes.at("parts").get<std::map<std::string, std::string>>();
    }
    stored.removed = shapes.value("removed", std::set<std::string>());
    return stored;
} catch (const json::exception&) {
    return std::nullopt; // Damaged. The model can still be shown without what these bodies add.
}

kernel::Plane3 PlaceFrom(const json& place) {
    return {VectorFrom(place.at("origin")), VectorFrom(place.at("normal")), VectorFrom(place.at("xDir"))};
}

} // namespace instructor::spark
