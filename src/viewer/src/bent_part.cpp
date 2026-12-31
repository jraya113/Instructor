#include "bent_part.hpp"

#include "instructor/flexible/plug.hpp"

#include <vtkCellArray.h>
#include <vtkFloatArray.h>
#include <vtkIdList.h>
#include <vtkNew.h>
#include <vtkPointData.h>
#include <vtkPoints.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace instructor::viewer {

flexible::Mesh MeshFrom(vtkPolyData& triangles) {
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

BentPart::BentPart(vtkPolyData& triangles, const flexible::Bendable& rest)
    : mesh_(flexible::Refined(MeshFrom(triangles), flexible::LongestEdgeFor(rest.line), rest.across), rest),
      across_(rest.across),
      neck_(rest.neck),
      carries_(rest.carries),
      drawn_(vtkSmartPointer<vtkPolyData>::New()) {
    const auto mesh = mesh_.In({rest.line});
    if (neck_) {
        radii_ = flexible::RadiiAlong(mesh, rest.line);
    }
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
    Show({rest.line});
}

bool BentPart::IsLike(const flexible::Bendable& rest) const {
    const auto isSame = [](const core::Vec3& a, const core::Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    const auto isSameTurn = [](const flexible::Rotation& a, const flexible::Rotation& b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w; };
    return std::ranges::equal(rest.line.points, AtRest().points, isSame) && std::ranges::equal(rest.line.frames, AtRest().frames, isSameTurn) &&
           rest.across.has_value() == across_.has_value() && (!across_ || isSame(*rest.across, *across_)) && rest.neck == neck_;
}

void BentPart::Show(const flexible::BentShape& shape) {
    Fill(*drawn_, shape);
    now_ = shape.line;
}

void BentPart::ShowOnTheWay(const core::Vec3& ahead) {
    const auto& line = AtRest();
    const auto& from = line.points.front();
    const auto& to = line.points.back();
    const core::Vec3 along{to.x - from.x, to.y - from.y, to.z - from.z};
    const double length = std::sqrt(along.x * along.x + along.y * along.y + along.z * along.z);
    const double way = (ahead.x * along.x + ahead.y * along.y + ahead.z * along.z) / length;
    if (neck_ && !isStiff_ && way != shownAhead_) { // Most of the time, nothing moves.
        shownAhead_ = way;
        Show({line, 1.0, flexible::WidthsOnTheWay(line, *neck_, radii_, way)});
    }
}

void BentPart::SetStiff(bool isStiff) {
    if (isStiff && !isStiff_) {
        shownAhead_ = 0.0;
        Show({AtRest()});
    }
    isStiff_ = isStiff;
}

vtkSmartPointer<vtkPolyData> BentPart::CopyIn(const flexible::BentShape& shape) const {
    auto copy = vtkSmartPointer<vtkPolyData>::New();
    copy->DeepCopy(drawn_);
    Fill(*copy, shape);
    return copy;
}

void BentPart::Fill(vtkPolyData& triangles, const flexible::BentShape& shape) const {
    const auto mesh = mesh_.In(shape);
    auto* points = triangles.GetPoints();
    auto* normals = triangles.GetPointData()->GetNormals();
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
    triangles.Modified();
}

} // namespace instructor::viewer
