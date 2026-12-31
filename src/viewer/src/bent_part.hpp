#pragma once

#include "instructor/flexible/bending.hpp"

#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace instructor::viewer {

[[nodiscard]] flexible::Mesh MeshFrom(vtkPolyData& triangles);

/// The triangles of a part that can bend, as VTK draws them.
class BentPart {
public:
    /// `triangles` is the part in the shape that the model has, as in `rest`.
    BentPart(vtkPolyData& triangles, const flexible::Bendable& rest);

    /// What to draw. It changes with each Show.
    [[nodiscard]] vtkPolyData* Triangles() const { return drawn_; }

    [[nodiscard]] const flexible::Line& AtRest() const { return mesh_.AtRest(); }

    void Show(const flexible::BentShape& shape);

    /// The line in the shape that was shown last
    [[nodiscard]] const flexible::Line& Now() const { return now_; }
    /// The parts that move with this one, see flexible::Bendable
    [[nodiscard]] const std::map<std::string, double>& Carries() const { return carries_; }
    void SetCarries(const std::map<std::string, double>& parts) { carries_ = parts; }
    /// Whether it bends in the way that `rest` says, so that it does not have to be made again
    [[nodiscard]] bool IsLike(const flexible::Bendable& rest) const;

    [[nodiscard]] bool IsPlug() const { return neck_.has_value(); }
    /// Shows a plug while it still has to move this way back to arrive, which is seen from its place. It is narrow where it
    /// is in its hole. The caller moves it.
    void ShowOnTheWay(const core::Vec3& ahead);
    /// A stiff plug keeps the shape of the model on its way.
    void SetStiff(bool isStiff);

    /// The part in another shape, as triangles of their own
    [[nodiscard]] vtkSmartPointer<vtkPolyData> CopyIn(const flexible::BentShape& shape) const;

private:
    void Fill(vtkPolyData& triangles, const flexible::BentShape& shape) const;

    flexible::BendingMesh mesh_;
    std::optional<core::Vec3> across_;
    std::optional<core::Neck> neck_;
    std::vector<double> radii_; // Of a plug
    double shownAhead_ = 0.0;
    bool isStiff_ = false;
    std::map<std::string, double> carries_;
    flexible::Line now_;
    vtkSmartPointer<vtkPolyData> drawn_;
};

} // namespace instructor::viewer
