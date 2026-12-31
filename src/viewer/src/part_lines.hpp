#pragma once

#include "instructor/core/model.hpp"

#include <vtkActor.h>
#include <vtkPolyData.h>
#include <vtkShaderProperty.h>
#include <vtkSmartPointer.h>

#include <vector>

// The dark lines that make shaded parts clear, as CAD programs draw them. Without them, nobody can tell a pale part from
// the light background or from another part of its color.
namespace instructor::viewer {

/// What the outlines of all parts in one view have in common
class OutlineShader {
public:
    OutlineShader();
    [[nodiscard]] vtkShaderProperty* Property() const { return property_; }
    /// The size of the view and the width of the lines, all in pixels. Call it before each drawing.
    void SetSize(int viewWidth, int viewHeight, double lineWidth);

private:
    vtkSmartPointer<vtkShaderProperty> property_;
};

/// The lines of one part: along its edges, and around its round faces, which have no edge where they turn away.
/// They cannot be picked. They follow the points of `triangles`, so they bend with it.
class PartLines {
public:
    PartLines() = default;
    PartLines(vtkPolyData& triangles, const OutlineShader& shader);

    /// To put them into a view, and where the part is
    [[nodiscard]] const std::vector<vtkSmartPointer<vtkActor>>& Actors() const { return actors_; }

    void SetWidth(double pixels);
    /// Lines for a part of this color. A see-through part has only its edges, because the outline would shine through it.
    void Paint(const core::Color& part, bool isSeeThrough);
    void Show(bool isShown);

private:
    [[nodiscard]] vtkActor* Edges() const { return actors_.front(); }

    std::vector<vtkSmartPointer<vtkActor>> actors_; // The edges, and then the outline when the part has round faces
    bool isShown_ = true;
    bool isSeeThrough_ = false;
};

} // namespace instructor::viewer
