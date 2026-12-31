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

} // namespace instructor::viewer
