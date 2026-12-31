#pragma once

#include "instructor/core/model.hpp"
#include "instructor/flexible/bending.hpp"

#include <vtkAbstractPicker.h>
#include <vtkActor.h>
#include <vtkPolyData.h>
#include <vtkRenderer.h>
#include <vtkSmartPointer.h>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace instructor::viewer {

class BentPart;
class OutlineShader;
class PartLines;

/// Draws a model with VTK. It knows no window: both apps put its renderer into theirs, and draw again
/// after a change.
class ModelView {
public:
    ModelView();
    ~ModelView();
    ModelView(const ModelView&) = delete;
    ModelView& operator=(const ModelView&) = delete;

    [[nodiscard]] vtkRenderer* Renderer() const { return renderer_; }

    /// How many pixels of the window one pixel of an ordinary screen has. The lines around the parts get wider with it, so
    /// that they are as clear on the fine screen of a tablet.
    void SetPixelRatio(double ratio);

    /// Shows this model in place of the one before, whole and seen from the front, right and top.
    void SetModel(const core::Model& model);

    /// Shows a part that is new, or that has another shape or color now. The camera stays, and the part cannot bend until
    /// the next SetFlexible.
    void SetPart(const core::Node& part);
    void RemovePart(const std::string& partId);
    /// Works out again where the parts are when they are apart. Call it after parts were added, changed or removed.
    void UpdateExplosion(const core::Model& model);

    /// IDs here can name an assembly, which stands for all parts in it.
    void SetHidden(const std::string& id, bool hidden);
    void ShowAll();
    [[nodiscard]] bool IsHidden(const std::string& partId) const;

    /// Lets the user look through these parts and no others, by their IDs. SetModel ends it.
    void SetSeeThrough(const std::set<std::string>& partIds);

    /// Highlights these parts and no others. Empty clears the selection.
    void Select(const std::set<std::string>& ids);

    /// 0 has all parts in their places, and 1 has them fully apart.
    void SetExplosion(double amount);
    [[nodiscard]] double Explosion() const { return explosion_; }

    /// Shows how parts come to their places: from 0, where they are far away, to 1, where they belong. `sides`
    /// says from where, by the ID of the part. See motion::SidesOfArrival. All other parts stay.
    void SetArrival(const std::map<std::string, core::Vec3>& sides, double progress);

    /// A tool that is shown at a part. It comes with the part and a little behind it.
    struct Tool {
        core::Model model; // In the place where it works
        std::string part;  // The ID of the part that it holds
        core::Vec3 side{}; // From where it comes. The length is 1.
    };
    /// Shows these tools in place of the ones before. SetModel removes them.
    void SetTools(const std::vector<Tool>& tools);

    /// Lets these parts bend, by their IDs, and no others. SetModel ends it. Parts that bend as before keep their
    /// triangles, so this is fast after small changes.
    void SetFlexible(const std::map<std::string, flexible::Bendable>& parts);

    /// Shows flexible parts in these shapes, by their IDs. Those that are not here have the shape of the model. A plug
    /// that is here keeps its shape while it arrives. The parts that a cable carries go with it.
    void SetShapes(const std::map<std::string, flexible::BentShape>& shapes);

    /// Also shows flexible parts pale in these shapes, by their IDs, such as those from before a step. For pictures,
    /// which cannot show the movement. Leaves out hidden parts. Takes the place of the pale ones before, and SetModel removes them.
    void SetPale(const std::map<std::string, flexible::BentShape>& shapes);

    /// The triangles of a part in the shape of the model. Empty for an ID that is not a part.
    [[nodiscard]] flexible::Mesh MeshOf(const std::string& partId) const;

    /// The part at this place of the window, counted in pixels from its lower left corner. Empty beside the model. A part
    /// behind one that is see-through comes first.
    [[nodiscard]] std::string PartAt(double x, double y) const;

    /// A place on the surface of the model
    struct Spot {
        core::Vec3 place{};
        core::Vec3 outward{}; // Away from the surface, towards the user. The length is 1.
        std::string part{};   // The ID of the part there. Empty on a tool
    };
    /// The spot at this place of the window, as for PartAt. Does not find the part `without`. Nothing beside the model.
    [[nodiscard]] std::optional<Spot> SpotAt(double x, double y, const std::string& without = {}) const;

    /// Moves the camera so that all that is shown fits, without turning it.
    void Fit();
    /// As SetModel does: all that is shown, seen from the front, right and top.
    void LookFromFront();

    /// From where the camera looks
    struct Camera {
        std::array<double, 3> position{};
        std::array<double, 3> focus{};
        std::array<double, 3> up{};
    };
    [[nodiscard]] Camera CameraNow() const;
    void SetCamera(const Camera& camera);

    // For touch, where no VTK interactor reads the input. Lengths are in shares of the height of the view.
    void Turn(double right, double down);
    void Move(double right, double down);
    /// Above 1 comes closer.
    void Zoom(double factor);

private:
    struct Part {
        vtkSmartPointer<vtkActor> actor;
        std::shared_ptr<PartLines> lines; // Always where `actor` is
        core::Color color;
        core::Vec3 move{};       // When fully apart
        core::Vec3 start{};      // From where it arrives, seen from its place. The length is 1 or 0.
        double missing = 0.0;    // The way that is still ahead
        vtkSmartPointer<vtkPolyData> triangles; // In the shape of the model
        std::shared_ptr<BentPart> bent{};       // Only for a part that can bend
        std::optional<flexible::Placement> carried{}; // Where a cable has taken it. Nothing when it is in its place
        bool isSelected = false;
        bool isSeeThrough = false;
    };

    struct ShownTool {
        std::vector<vtkSmartPointer<vtkActor>> actors; // Their surfaces and lines
        std::string part;
        core::Vec3 side{};
    };

    [[nodiscard]] std::string PartOf(const vtkActor* actor) const; // Its ID. Empty for one that is no part
    /// Picks what is behind the see-through parts, and otherwise one of these. Never `without`.
    bool PickAt(vtkAbstractPicker& picker, double x, double y, const std::string& without) const;
    void PlaceParts();
    void Carry(); // The parts that go with a cable, to where that has them now
    /// Makes the lines of these triangles, and adds them to what is drawn.
    [[nodiscard]] std::shared_ptr<PartLines> AddLinesTo(vtkPolyData& triangles) const;
    /// Gives the part new lines, after its triangles have changed.
    void RenewLines(Part& part) const;
    void Remove(const PartLines& lines) const;
    void PrepareOutlines(); // For the size that the view has now
    static void Paint(const Part& part); // In its color or as selected, and see-through or not
    static void Show(const Part& part, bool isShown);

    vtkSmartPointer<vtkRenderer> renderer_;
    std::unique_ptr<OutlineShader> outlines_;
    double lineWidth_;
    unsigned long beforeDrawing_; // VTK's number for the call of PrepareOutlines
    std::map<std::string, Part> parts_;
    std::vector<ShownTool> tools_;
    std::vector<vtkSmartPointer<vtkActor>> pale_;
    double explosion_ = 0.0;
    double arrivalLength_ = 0.0; // How far away parts start
    double ahead_ = 0.0;         // The share of the arrival that is still to come
};

} // namespace instructor::viewer
