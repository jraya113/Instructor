#pragma once

#include "instructor/core/model.hpp"

#include <vtkActor.h>
#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

// Makes what VTK draws for a part.
namespace instructor::viewer {

/// The triangles of a shape. Null when it has none.
[[nodiscard]] vtkSmartPointer<vtkPolyData> PolygonsOf(const core::Shape& shape);

[[nodiscard]] vtkSmartPointer<vtkActor> ActorOf(vtkPolyData* triangles, const core::Color& color);

/// Thin lines along the edges of the shape. Without them, nobody can tell a pale part from the light background or from
/// another part of its color. They cannot be picked.
[[nodiscard]] vtkSmartPointer<vtkActor> EdgesOf(vtkPolyData& triangles);

/// The color of the edges of a part with this color: darker, and lighter for a dark part
[[nodiscard]] core::Color EdgeColorOf(const core::Color& part);

} // namespace instructor::viewer
