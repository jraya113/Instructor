#include "part_lines.hpp"

#include "instructor/core/sharp_edges.hpp"

#include <vtkCellArray.h>
#include <vtkDataArray.h>
#include <vtkIdList.h>
#include <vtkNew.h>
#include <vtkPointData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkUniforms.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace instructor::viewer {

namespace {

using Triangles = std::vector<std::array<std::uint32_t, 3>>;

constexpr double kSeeThroughEdges = 0.5; // How much is left of the edges of a see-through part

// The outline is the back of the part, a little larger than the part itself. So only a rim of it is seen. Each point moves
// by the width of the line on the screen, to the side where its normal points.
constexpr const char* kPosition = "//VTK::PositionVC::Impl";
constexpr const char* kMoveOutwards = R"(//VTK::PositionVC::Impl
  vec4 outwards = MCDCMatrix * vec4(normalMC, 0.0);
  vec2 aside = (outwards.xy * gl_Position.w - gl_Position.xy * outwards.w) / outlineSize;
  if (dot(aside, aside) > 0.0) {
    gl_Position.xy += normalize(aside) * outlineSize * gl_Position.w;
  }
)";

Triangles CellsOf(vtkPolyData& triangles) {
    Triangles cells;
    const vtkNew<vtkIdList> corners;
    auto* polygons = triangles.GetPolys();
    for (polygons->InitTraversal(); polygons->GetNextCell(corners) != 0;) {
        if (corners->GetNumberOfIds() == 3) {
            cells.push_back({static_cast<std::uint32_t>(corners->GetId(0)), static_cast<std::uint32_t>(corners->GetId(1)), static_cast<std::uint32_t>(corners->GetId(2))});
        }
    }
    return cells;
}

/// Whether some face is round. Then its normals differ within a triangle.
bool HasRoundFaces(vtkPolyData& triangles, const Triangles& cells) {
    auto* normals = triangles.GetPointData()->GetNormals();
    if (!normals) {
        return false;
    }
    constexpr double kFlat = 0.9999; // The cosine of less than one degree
    return std::ranges::any_of(cells, [normals](const auto& cell) {
        std::array<double, 3> a{};
        std::array<double, 3> b{};
        std::array<double, 3> c{};
        normals->GetTuple(cell[0], a.data());
        normals->GetTuple(cell[1], b.data());
        normals->GetTuple(cell[2], c.data());
        const auto dot = [&a](const auto& other) { return a[0] * other[0] + a[1] * other[1] + a[2] * other[2]; };
        return dot(b) < kFlat || dot(c) < kFlat;
    });
}

vtkSmartPointer<vtkActor> LineActor(vtkPolyData* data) {
    const vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(data);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->PickableOff();
    return actor;
}

core::SharpEdges SharpEdgesIn(vtkPolyData& triangles, const Triangles& cells) {
    std::vector<std::array<float, 3>> points(static_cast<std::size_t>(triangles.GetNumberOfPoints()));
    for (std::size_t i = 0; i < points.size(); ++i) {
        double p[3];
        triangles.GetPoint(static_cast<vtkIdType>(i), p);
        points[i] = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
    }
    std::vector<std::array<float, 3>> normals;
    if (auto* given = triangles.GetPointData()->GetNormals()) {
        for (vtkIdType i = 0; i < given->GetNumberOfTuples(); ++i) {
            const double* n = given->GetTuple3(i);
            normals.push_back({static_cast<float>(n[0]), static_cast<float>(n[1]), static_cast<float>(n[2])});
        }
    }
    return core::SharpEdgesOf(points, normals, cells);
}

vtkSmartPointer<vtkActor> EdgesOf(vtkPolyData& triangles, const core::SharpEdges& edges) {
    const vtkNew<vtkCellArray> lines;
    for (const auto& [from, to] : edges.lines) {
        lines->InsertNextCell({static_cast<vtkIdType>(from), static_cast<vtkIdType>(to)});
    }
    const vtkNew<vtkPolyData> data;
    data->SetPoints(triangles.GetPoints());
    data->SetLines(lines);
    auto actor = LineActor(data);
    // A little towards the user. Otherwise the part below would cover half of the line where another part stands on it.
    constexpr double kCloser = -30.0;
    vtkPolyDataMapper::SafeDownCast(actor->GetMapper())->SetRelativeCoincidentTopologyLineOffsetParameters(0.0, kCloser);
    actor->GetProperty()->LightingOff();
    return actor;
}

vtkSmartPointer<vtkActor> OutlineOf(vtkPolyData& triangles, bool isClosed, const OutlineShader& shader) {
    auto actor = LineActor(&triangles);
    // VTK draws surfaces a little further away, and more so at a slant. That would hide the outline behind another part that
    // touches this one. But a thin sheet must be in front of its own back, or that would cover it.
    double slant = 0.0;
    double always = 0.0;
    vtkMapper::GetResolveCoincidentTopologyPolygonOffsetParameters(slant, always);
    constexpr double kBehind = 8.0;
    vtkPolyDataMapper::SafeDownCast(actor->GetMapper())
        ->SetRelativeCoincidentTopologyPolygonOffsetParameters(isClosed ? -slant : 0.0, isClosed ? -always : kBehind);
    actor->SetShaderProperty(shader.Property());
    auto* look = actor->GetProperty();
    look->FrontfaceCullingOn();
    look->SetAmbient(1.0); // One color everywhere. Without any lighting, VTK would leave out the normals.
    look->SetDiffuse(0.0);
    look->SetSpecular(0.0);
    return actor;
}

/// Darker than the part, and lighter for a dark part
core::Color LineColorFor(const core::Color& part) {
    const double brightness = 0.3 * part.r + 0.59 * part.g + 0.11 * part.b;
    constexpr double kDark = 0.2;
    const auto mix = [isDark = brightness < kDark](double value) { return isDark ? value + 0.5 * (1.0 - value) : 0.22 * value; };
    return {mix(part.r), mix(part.g), mix(part.b)};
}

} // namespace

OutlineShader::OutlineShader() : property_(vtkSmartPointer<vtkShaderProperty>::New()) {
    property_->AddVertexShaderReplacement(kPosition, true, kMoveOutwards, false);
    SetSize(1, 1, 1.0);
}

void OutlineShader::SetSize(int viewWidth, int viewHeight, double lineWidth) {
    const std::array<float, 2> size{static_cast<float>(2.0 * lineWidth / std::max(viewWidth, 1)), static_cast<float>(2.0 * lineWidth / std::max(viewHeight, 1))};
    property_->GetVertexCustomUniforms()->SetUniform2f("outlineSize", size.data()); // The view is 2 wide and 2 high for OpenGL.
}

PartLines::PartLines(vtkPolyData& triangles, const OutlineShader& shader) {
    const auto cells = CellsOf(triangles);
    const auto edges = SharpEdgesIn(triangles, cells);
    actors_.push_back(EdgesOf(triangles, edges));
    if (HasRoundFaces(triangles, cells)) {
        actors_.push_back(OutlineOf(triangles, edges.isClosed, shader));
    }
}

void PartLines::SetWidth(double pixels) {
    Edges()->GetProperty()->SetLineWidth(static_cast<float>(pixels));
}

void PartLines::Paint(const core::Color& part, bool isSeeThrough) {
    const auto color = LineColorFor(part);
    for (const auto& actor : actors_) {
        actor->GetProperty()->SetColor(color.r, color.g, color.b);
    }
    Edges()->GetProperty()->SetOpacity(isSeeThrough ? kSeeThroughEdges : 1.0);
    isSeeThrough_ = isSeeThrough;
    Show(isShown_);
}

void PartLines::Show(bool isShown) {
    isShown_ = isShown;
    for (const auto& actor : actors_) {
        actor->SetVisibility(isShown && (actor == actors_.front() || !isSeeThrough_) ? 1 : 0);
    }
}

} // namespace instructor::viewer
