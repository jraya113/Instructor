#include "instructor/assistant/model_report.hpp"

#include "spark3d/assembly/clearance.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>

namespace instructor::assistant {

namespace {

using nlohmann::json;
using spark3d::assembly::PairState;
using spark3d::kernel::BoundingBox;

constexpr std::size_t kMostParts = 60;    // Whose neighbors are looked for
constexpr std::size_t kMostNear = 200;    // Parts that are measured
constexpr std::chrono::seconds kLongest(20); // Author cannot be used meanwhile.

double DistanceBetween(const BoundingBox& a, const BoundingBox& b) {
    const auto gap = [](double min1, double max1, double min2, double max2) { return std::max({0.0, min2 - max1, min1 - max2}); };
    return std::hypot(gap(a.min.x, a.max.x, b.min.x, b.max.x), gap(a.min.y, a.max.y, b.min.y, b.max.y), gap(a.min.z, a.max.z, b.min.z, b.max.z));
}

struct Candidate {
    const core::Node* part = nullptr;
    std::string wanted{}; // The ID that was asked for and that the part belongs to. Empty for all others
    double distance = 0.0;
};

/// The parts that were asked for, and then all others whose boxes are near, the nearest first
std::vector<Candidate> Near(const core::Model& model, const std::vector<std::string>& ids, double within, const PartBoxes& boxes) {
    std::vector<Candidate> wanted;
    std::vector<Candidate> others;
    for (const auto* part : core::PartsOf(model)) {
        const auto id = std::ranges::find_if(ids, [part](const auto& each) { return core::IsInNode(part->id, each); });
        (id == ids.end() ? others : wanted).push_back({part, id == ids.end() ? std::string() : *id});
    }
    for (auto& other : others) {
        other.distance = within + 1.0;
        for (const auto& part : wanted) {
            const auto a = boxes.Of(part.part->id);
            const auto b = boxes.Of(other.part->id);
            if (a && b) {
                other.distance = std::min(other.distance, DistanceBetween(*a, *b));
            }
        }
    }
    std::erase_if(others, [within](const auto& other) { return other.distance > within; });
    std::ranges::stable_sort(others, {}, &Candidate::distance);
    wanted.insert(wanted.end(), others.begin(), others.end());
    return wanted;
}

const char* NameOf(PairState state) {
    switch (state) {
    case PairState::Overlap:
        return "overlaps"; // Also a screw in a thread
    case PairState::Touch:
        return "touches";
    case PairState::TooClose:
        return "is near";
    case PairState::NotChecked:
        return "not measured";
    }
    return "not measured";
}

} // namespace

core::Result<json> DescribeNeighbors(const core::Project& project, const std::vector<std::string>& ids, double within, const PartBoxes& boxes) {
    using Out = core::Result<json>;
    for (const auto& id : ids) {
        if (!core::FindNode(project.model, id)) {
            return Out::Failure("There is no part with the ID " + id + ".");
        }
    }
    auto near = Near(project.model, ids, within, boxes);
    const auto asked = static_cast<std::size_t>(std::ranges::count_if(near, [](const auto& each) { return !each.wanted.empty(); }));
    if (asked > kMostParts) {
        return Out::Failure("These are " + std::to_string(asked) + " parts. Ask for at most " + std::to_string(kMostParts) + " at once.");
    }
    const bool leftOut = near.size() - asked > kMostNear;
    near.resize(std::min(near.size(), asked + kMostNear));

    std::vector<spark3d::assembly::CheckedPart> parts;
    spark3d::assembly::ClearanceOptions options{.least = within, .withTouching = true};
    std::map<std::string, const Candidate*> byId;
    for (std::size_t i = 0; i < near.size(); ++i) {
        parts.push_back({near[i].part->id, near[i].part->shape});
        byId[near[i].part->id] = &near[i];
        for (std::size_t j = i + 1; j < near.size(); ++j) {
            if (near[i].wanted == near[j].wanted) { // Neither tells anything about a part that was asked for.
                options.ignored.insert(spark3d::assembly::PairKey(near[i].part->id, near[j].part->id));
            }
        }
    }
    const auto end = std::chrono::steady_clock::now() + kLongest;
    const auto report = spark3d::assembly::CheckClearances(parts, options, [end](double) { return std::chrono::steady_clock::now() < end; });

    json out = json::object();
    for (const auto& id : ids) {
        out[id] = json::array();
    }
    const auto add = [&](const std::string& of, const std::string& other, const auto& pair) {
        const auto& candidate = *byId.at(of);
        if (candidate.wanted.empty()) {
            return;
        }
        json entry{{"id", other}, {"name", byId.at(other)->part->name}, {"how", NameOf(pair.state)}};
        if (pair.state == PairState::TooClose) {
            entry["distance"] = std::round(pair.distance * 1000.0) / 1000.0;
        }
        if (candidate.wanted != of) {
            entry["at"] = of; // Which part of the assembly
        }
        out[candidate.wanted].push_back(std::move(entry));
    };
    for (const auto& pair : report.pairs) {
        add(pair.a, pair.b, pair);
        add(pair.b, pair.a, pair);
    }
    json answer{{"neighbors", std::move(out)}};
    if (report.wasStopped || leftOut) {
        answer["remark"] = "This is not complete, because there was too much to measure. Ask for fewer parts at once.";
    }
    return Out::Success(std::move(answer));
}

} // namespace instructor::assistant
