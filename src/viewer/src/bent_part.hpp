#pragma once

#include "instructor/flexible/bending.hpp"

#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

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

    /// The part in another shape, as triangles of their own
    [[nodiscard]] vtkSmartPointer<vtkPolyData> CopyIn(const flexible::BentShape& shape) const;

private:
    void Fill(vtkPolyData& triangles, const flexible::BentShape& shape) const;

    flexible::BendingMesh mesh_;
    vtkSmartPointer<vtkPolyData> drawn_;
};

} // namespace instructor::viewer
