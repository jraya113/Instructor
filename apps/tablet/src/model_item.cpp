#include "model_item.hpp"

#include "instructor/viewer/model_view.hpp"

#include <vtkObject.h>
#include <vtkObjectFactory.h>
#include <vtkRenderWindow.h>

#include <utility>

namespace instructor::tablet {

namespace {

/// Lets VTK's item own a ModelView, because it only owns objects of VTK.
class ViewHolder : public vtkObject {
public:
    static ViewHolder* New();
    vtkTypeMacro(ViewHolder, vtkObject)
    viewer::ModelView view;
};
vtkStandardNewMacro(ViewHolder);

void ShowStepIn(viewer::ModelView& view, const core::Project& project, const std::set<std::string>& missing, const std::set<std::string>& added,
                double arrival) {
    for (const auto* part : PartsOf(project.model)) {
        view.SetHidden(part->id, missing.contains(part->id));
    }
    view.Select(added);
    view.SetArrival(added, arrival);
}

} // namespace

ModelItem::ModelItem(QQuickItem* parent) : QQuickVTKItem(parent) {
    // The gestures are in GestureSurface.qml. VTK would take the input for its own ones.
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(false);
    setAcceptTouchEvents(false);
}

void ModelItem::SetPlayer(Player* player) {
    if (player_ == player) {
        return;
    }
    if (player_) {
        player_->disconnect(this);
    }
    player_ = player;
    if (player_) {
        connect(player_, &Player::projectChanged, this, &ModelItem::ShowProject);
        connect(player_, &Player::stepChanged, this, &ModelItem::ShowStep);
        connect(player_, &QObject::destroyed, this, [this] { player_ = nullptr; });
        ShowProject();
    }
    emit playerChanged();
}

QQuickVTKItem::vtkUserData ModelItem::initializeVTK(vtkRenderWindow* window) {
    // Qt calls this again when it made the drawing surface new, so everything is set here.
    auto holder = vtkSmartPointer<ViewHolder>::New();
    window->AddRenderer(holder->view.Renderer());
    if (player_ && player_->Project()) {
        holder->view.SetModel(player_->Project()->model);
        ShowStepIn(holder->view, *player_->Project(), player_->MissingParts(), player_->NewParts(), arrival_);
    }
    return holder;
}

void ModelItem::Change(std::function<void(viewer::ModelView&)> change) {
    dispatch_async([change = std::move(change)](vtkRenderWindow*, vtkUserData data) {
        if (auto* holder = ViewHolder::SafeDownCast(data)) {
            change(holder->view);
        }
    });
    scheduleRender();
}

void ModelItem::ShowProject() {
    if (const auto project = player_->Project()) {
        Change([project](viewer::ModelView& view) { view.SetModel(project->model); });
        ShowStep();
    }
}

void ModelItem::ShowStep() {
    if (const auto project = player_->Project()) {
        Change([project, missing = player_->MissingParts(), added = player_->NewParts(), arrival = arrival_](viewer::ModelView& view) {
            ShowStepIn(view, *project, missing, added, arrival);
        });
    }
}

void ModelItem::SetArrival(double arrival) {
    if (qFuzzyCompare(arrival_ + 1.0, arrival + 1.0)) {
        return;
    }
    arrival_ = arrival;
    if (player_ && player_->Project()) {
        Change([added = player_->NewParts(), arrival](viewer::ModelView& view) { view.SetArrival(added, arrival); });
    }
    emit arrivalChanged();
}

void ModelItem::turn(double dx, double dy) {
    if (height() > 0.0) {
        Change([x = dx / height(), y = dy / height()](viewer::ModelView& view) { view.Turn(x, y); });
    }
}

void ModelItem::move(double dx, double dy) {
    if (height() > 0.0) {
        Change([x = dx / height(), y = dy / height()](viewer::ModelView& view) { view.Move(x, y); });
    }
}

void ModelItem::zoom(double factor) {
    Change([factor](viewer::ModelView& view) { view.Zoom(factor); });
}

void ModelItem::fit() {
    Change([](viewer::ModelView& view) { view.Fit(); });
}

} // namespace instructor::tablet
