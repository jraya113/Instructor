#pragma once

#include "instructor/core/project.hpp"
#include "instructor/motion/shape_changes.hpp"

#include <QObject>
#include <QVariantAnimation>

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>

namespace instructor::desktop {

class ViewWidget;

/// What the 3D view of Author shows of a step: its parts and tools, and how they move. It also knows the parts that the
/// author hid in the list of parts. Call ViewWidget::Redraw after a change.
class StepDisplay final : public QObject {
    Q_OBJECT

public:
    /// Shows the project as it is at each call, so both have to stay where they are.
    StepDisplay(const core::Project& project, ViewWidget& view, QObject* parent);

    /// Shows the model without the parts that come later. All of it without a step. The movement stays as far as it is.
    void Show(std::optional<std::size_t> step);
    /// Shows how the parts of the step come to their places and change their shapes.
    void Play(std::size_t step);
    [[nodiscard]] bool IsPlaying() const { return arriving_.state() == QAbstractAnimation::Running; }
    /// Ends the movement where it is.
    void Stop() { arriving_.stop(); }
    /// Ends the movement. The next step that is shown has its parts in their places.
    void Finish();

    /// Shows the movement as far as it is, for example after the view had other shapes.
    void ShowMovement() { ShowProgress(progress_); }
    /// Shows all parts of the step in their places.
    void ShowEnd() { ShowProgress(1.0); }
    /// Shows the shapes before the step pale, of the parts that change their shape in it.
    void ShowShapesBefore();

    // Of the flexible parts in the step that the view shows. Empty without a step
    [[nodiscard]] std::map<std::string, flexible::BentShape> ShapesAtEnd() const;
    [[nodiscard]] std::set<std::string> Moving() const;

    /// The parts that the author hid, by their IDs. The next Show looks at them.
    [[nodiscard]] std::set<std::string>& HiddenByAuthor() { return hidden_; }

    /// Makes the tools again at the next Show, because the model has changed.
    void ForgetTools() { toolsOf_.reset(); }
    /// There is another project now.
    void Forget();

private:
    void ShowProgress(double progress); // From 0, where the step begins, to 1, where it is done
    void ShowTools(std::optional<std::size_t> step); // On the screws that they fit

    const core::Project& project_;
    ViewWidget& view_;
    QVariantAnimation arriving_;
    double progress_ = 1.0;
    std::map<std::string, core::Vec3> sides_; // From where the parts of the step arrive
    std::optional<motion::ShapeChanges> changes_; // Of the flexible parts in the step that the view shows
    std::optional<core::Step> toolsOf_; // The step whose tools the view shows, as it was then
    std::set<std::string> hidden_; // By the author
};

} // namespace instructor::desktop
