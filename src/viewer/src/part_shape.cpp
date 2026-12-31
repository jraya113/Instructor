#include "part_shape.hpp"

#include "instructor/core/sharp_edges.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/mesh_shape.hpp"

#include <vtkCellArray.h>
#include <vtkFloatArray.h>
#include <vtkNew.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace instructor::viewer {

namespace {

constexpr double kFineness = 0.001; // Largest distance of the triangles from the shape, as a share of its size
constexpr double kFinest = 0.01;    // In millimeters

} // namespace

vtkSmartPointer<vtkPolyData> PolygonsOf(const core::Shape& shape) {
    const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(shape);
    if (!box) {
        return nullptr;
    }
    const double size = std::max({box.value.SizeX(), box.value.SizeY(), box.value.SizeZ()});
    auto mesh = spark3d::io::IoPipeline::TessellateShape(shape, std::max(size * kFineness, kFinest));
    if (!mesh || mesh.value.Empty()) {
        return nullptr;
    }
    if (spark3d::kernel::IsMesh(shape)) { // The faces of other shapes have points of their own already.
        core::SplitAtSharpEdges(mesh.value.positions, mesh.value.normals, mesh.value.triangles);
    }
    const vtkNew<vtkPoints> points;
    for (const auto& p : mesh.value.positions) {
        points->InsertNextPoint(p[0], p[1], p[2]);
    }
    const vtkNew<vtkCellArray> cells;
    for (const auto& t : mesh.value.triangles) {
        cells->InsertNextCell({static_cast<vtkIdType>(t[0]), static_cast<vtkIdType>(t[1]), static_cast<vtkIdType>(t[2])});
    }
    auto data = vtkSmartPointer<vtkPolyData>::New();
    data->SetPoints(points);
    data->SetPolys(cells);
    if (mesh.value.normals.size() == mesh.value.positions.size()) {
        const vtkNew<vtkFloatArray> normals;
        normals->SetNumberOfComponents(3);
        for (const auto& n : mesh.value.normals) {
            normals->InsertNextTuple3(n[0], n[1], n[2]);
        }
        data->GetPointData()->SetNormals(normals);
    }
    return data;
}

vtkSmartPointer<vtkActor> ActorOf(vtkPolyData* triangles, const core::Color& color) {
    const vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(triangles);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(color.r, color.g, color.b);
    actor->GetProperty()->SetSpecular(0.2);
    actor->GetProperty()->SetSpecularPower(20.0);
    return actor;
}

} // namespace instructor::viewer
