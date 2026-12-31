#pragma once

#include "instructor/core/project.hpp"
#include "instructor/motion/shape_changes.hpp"
#include "spark3d/io/io_types.hpp"

#include <nlohmann/json_fwd.hpp>

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace instructor::publish {

/// The changes of shape in all steps, for browsers. The shapes are worked out here, some for each movement, and the
/// viewer only moves the triangles along. docs/browser_viewer.md has the format.
class Bends {
public:
    explicit Bends(const core::Project& project);

    /// Whether the part has another shape than in the model in any step, or is a plug that arrives in one
    [[nodiscard]] bool Has(const std::string& part) const;

    /// With triangles that are small enough to bend. Only for a part that Has.
    [[nodiscard]] spark3d::io::TriangleMesh Refined(const std::string& part, const spark3d::io::TriangleMesh& mesh) const;

    /// How the mesh from Refined follows its line, and the line in each step. The numbers go to the end of `bytes`.
    /// `places` has the place of each part in the list of the viewer, by its ID.
    [[nodiscard]] nlohmann::json Write(const std::string& part, const spark3d::io::TriangleMesh& mesh, const std::map<std::string, std::size_t>& places,
                                       std::string& bytes) const;

    /// For each step, how many movements it has, one after the other
    [[nodiscard]] std::vector<int> Legs() const;

private:
    std::map<std::string, flexible::Bendable> parts_; // Those that change
    std::vector<motion::ShapeChanges> steps_;
};

} // namespace instructor::publish
