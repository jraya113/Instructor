#pragma once

#include "instructor/flexible/bending.hpp"

#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

#include <optional>

namespace instructor::viewer {

/// The triangles of a part that can bend, as VTK draws them.
class BentPart {
public:
    /// `triangles` is the part in the shape that the model has, and `rest` the line through it there.
    BentPart(vtkPolyData& triangles, const flexible::Line& rest, const std::optional<core::Vec3>& across);

    /// What to draw. It changes with each Show.
    [[nodiscard]] vtkPolyData* Triangles() const { return drawn_; }

    [[nodiscard]] const flexible::Line& AtRest() const { return mesh_.AtRest(); }

    void Show(const flexible::Line& shape, const flexible::Squeeze& squeeze);

private:
    flexible::BendingMesh mesh_;
    vtkSmartPointer<vtkPolyData> drawn_;
};

} // namespace instructor::viewer
