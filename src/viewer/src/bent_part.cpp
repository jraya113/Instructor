#include "bent_part.hpp"

#include <vtkCellArray.h>
#include <vtkFloatArray.h>
#include <vtkIdList.h>
#include <vtkNew.h>
#include <vtkPointData.h>
#include <vtkPoints.h>

#include <cstdint>
#include <utility>

namespace instructor::viewer {

namespace {

flexible::Mesh MeshOf(vtkPolyData& triangles) {
    flexible::Mesh mesh;
    auto* normals = triangles.GetPointData()->GetNormals();
    for (vtkIdType i = 0; i < triangles.GetNumberOfPoints(); ++i) {
        const double* p = triangles.GetPoint(i);
        mesh.points.push_back({p[0], p[1], p[2]});
        const double* n = normals ? normals->GetTuple3(i) : nullptr;
        mesh.normals.push_back(n ? core::Vec3{n[0], n[1], n[2]} : core::Vec3{});
    }
    const vtkNew<vtkIdList> corners;
    auto* cells = triangles.GetPolys();
    for (cells->InitTraversal(); cells->GetNextCell(corners) != 0;) {
        mesh.triangles.push_back({static_cast<std::uint32_t>(corners->GetId(0)), static_cast<std::uint32_t>(corners->GetId(1)),
                                  static_cast<std::uint32_t>(corners->GetId(2))});
    }
    return mesh;
}

/// Short enough that a triangle follows the bends of the line, and not shorter, because each one costs time.
double LongestEdge(const flexible::Line& line) {
    constexpr double kPieces = 1.5;
    return kPieces * flexible::LengthOf(line.points) / static_cast<double>(line.points.size() - 1);
}

} // namespace

BentPart::BentPart(vtkPolyData& triangles, const flexible::Line& rest, const std::optional<core::Vec3>& across)
    : mesh_(flexible::Refined(MeshOf(triangles), LongestEdge(rest), across), rest, across), drawn_(vtkSmartPointer<vtkPolyData>::New()) {
    const auto mesh = mesh_.In(rest);
    const vtkNew<vtkCellArray> cells;
    for (const auto& t : mesh.triangles) {
        cells->InsertNextCell({static_cast<vtkIdType>(t[0]), static_cast<vtkIdType>(t[1]), static_cast<vtkIdType>(t[2])});
    }
    drawn_->SetPoints(vtkNew<vtkPoints>());
    drawn_->SetPolys(cells);
    if (triangles.GetPointData()->GetNormals()) {
        const vtkNew<vtkFloatArray> normals;
        normals->SetNumberOfComponents(3);
        drawn_->GetPointData()->SetNormals(normals);
    }
    Show(rest, {});
}

void BentPart::Show(const flexible::Line& shape, const flexible::Squeeze& squeeze) {
    const auto mesh = mesh_.In(shape, squeeze);
    auto* points = drawn_->GetPoints();
    auto* normals = drawn_->GetPointData()->GetNormals();
    points->SetNumberOfPoints(static_cast<vtkIdType>(mesh.points.size()));
    if (normals) {
        normals->SetNumberOfTuples(static_cast<vtkIdType>(mesh.points.size()));
    }
    for (std::size_t i = 0; i < mesh.points.size(); ++i) {
        const auto id = static_cast<vtkIdType>(i);
        points->SetPoint(id, mesh.points[i].x, mesh.points[i].y, mesh.points[i].z);
        if (normals) {
            normals->SetTuple3(id, mesh.normals[i].x, mesh.normals[i].y, mesh.normals[i].z);
        }
    }
    points->Modified();
    if (normals) {
        normals->Modified();
    }
    drawn_->Modified();
}

} // namespace instructor::viewer
