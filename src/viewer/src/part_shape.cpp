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

vtkSmartPointer<vtkActor> EdgesOf(vtkPolyData& triangles) {
    std::vector<std::array<float, 3>> points(static_cast<std::size_t>(triangles.GetNumberOfPoints()));
    for (std::size_t i = 0; i < points.size(); ++i) {
        double p[3];
        triangles.GetPoint(static_cast<vtkIdType>(i), p);
        points[i] = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
    }
    std::vector<std::array<std::uint32_t, 3>> cells;
    const vtkNew<vtkIdList> corners;
    auto* polygons = triangles.GetPolys();
    for (polygons->InitTraversal(); polygons->GetNextCell(corners) != 0;) {
        if (corners->GetNumberOfIds() == 3) {
            cells.push_back({static_cast<std::uint32_t>(corners->GetId(0)), static_cast<std::uint32_t>(corners->GetId(1)), static_cast<std::uint32_t>(corners->GetId(2))});
        }
    }
    const vtkNew<vtkCellArray> lines;
    for (const auto& [from, to] : core::SharpEdgesOf(points, cells)) {
        lines->InsertNextCell({static_cast<vtkIdType>(from), static_cast<vtkIdType>(to)});
    }
    const vtkNew<vtkPolyData> data;
    data->SetPoints(triangles.GetPoints());
    data->SetLines(lines);
    const vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(data);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->LightingOff();
    actor->GetProperty()->SetLineWidth(1.2F);
    actor->PickableOff();
    return actor;
}

core::Color EdgeColorOf(const core::Color& part) {
    const double brightness = 0.3 * part.r + 0.59 * part.g + 0.11 * part.b;
    constexpr double kDark = 0.3;
    const auto mix = [isDark = brightness < kDark](double value) { return isDark ? value + 0.45 * (1.0 - value) : 0.42 * value; };
    return {mix(part.r), mix(part.g), mix(part.b)};
}

} // namespace instructor::viewer
