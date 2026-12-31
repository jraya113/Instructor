#pragma once

#include "instructor/core/project.hpp"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace instructor::assistant {

/// The boxes around the parts of a model. Finding them takes a while in large models, so keep it as long as the model
/// stays the same.
class PartBoxes {
public:
    explicit PartBoxes(const core::Model& model);

    /// Of a part, or of all parts in an assembly. Nothing for an ID without shapes
    [[nodiscard]] std::optional<spark3d::kernel::BoundingBox> Of(const std::string& id) const;
    /// Whether this is still the model that the boxes belong to
    [[nodiscard]] bool Fit(const core::Model& model) const;

private:
    std::vector<std::pair<std::string, core::Shape>> parts_;
    std::map<std::string, spark3d::kernel::BoundingBox> boxes_;
};

struct PartsWanted {
    std::string in{};         // Only what is in this assembly. Empty for the whole model
    std::string search{};     // Only parts whose name has this text. Capital letters do not matter
    std::optional<int> depth{}; // How many levels of assemblies to open. All when the model is small enough
};

/// The tree of the model for an AI program: names, IDs, sizes and places in millimeters. Equal parts beside each other are
/// one entry with several IDs. The error is a sentence for the AI program.
[[nodiscard]] core::Result<nlohmann::json> DescribeParts(const core::Project& project, const PartsWanted& wanted, const PartBoxes& boxes);

/// The whole instruction as it is: title, steps and what they have.
[[nodiscard]] nlohmann::json DescribeInstruction(const core::Project& project);
[[nodiscard]] nlohmann::json DescribeStep(const core::Project& project, std::size_t position);

/// Which parts touch these ones or are closer to them than `within` millimeters. It shows what a screw holds together.
[[nodiscard]] core::Result<nlohmann::json> DescribeNeighbors(const core::Project& project, const std::vector<std::string>& ids, double within,
                                                             const PartBoxes& boxes);

} // namespace instructor::assistant
