#include "model_item.hpp"

#include "instructor/core/step_sight.hpp"
#include "instructor/motion/arrival.hpp"
#include "instructor/motion/shape_changes.hpp"
#include "instructor/motion/tool_places.hpp"
#include "instructor/viewer/model_view.hpp"

#include <QPointer>
#include <QQuickWindow>

#include <vtkObject.h>
#include <vtkObjectFactory.h>
#include <vtkRenderWindow.h>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace instructor::tablet {

/// Lets VTK's item own a ModelView, because it only owns objects of VTK.
class ViewHolder : public vtkObject {
public:
    static ViewHolder* New();
    vtkTypeMacro(ViewHolder, vtkObject)
    viewer::ModelView view;
    std::map<std::string, core::Vec3> sides; // From where the parts of the step arrive
    std::optional<motion::ShapeChanges> changes; // Of the flexible parts in the step
};
vtkStandardNewMacro(ViewHolder);

namespace {

void ShowProjectIn(ViewHolder& holder, const core::Project& project) {
    holder.view.SetModel(project.model);
    holder.view.SetFlexible(motion::BendableParts(project));
}

/// `progress` goes from 0, where the step begins, to 1, where it is done.
void ShowProgressIn(ViewHolder& holder, double progress) {
    if (holder.changes) {
        holder.view.SetArrival(holder.sides, holder.changes->ArrivalAt(progress));
        holder.view.SetShapes(holder.changes->ShapesAt(progress));
    }
}

void ShowStepIn(ViewHolder& holder, const core::Project& project, std::size_t step, const std::set<std::string>& missing,
                const std::set<std::string>& added, double progress) {
    const auto sight = core::SightIn(project, step);
    for (const auto* part : PartsOf(project.model)) {
        holder.view.SetHidden(part->id, missing.contains(part->id) || sight.hidden.contains(part->id));
    }
    holder.view.SetSeeThrough(sight.seeThrough);
    holder.sides = motion::SidesOfArrival(project, step); // Here, because this thread also makes the triangles
    std::vector<viewer::ModelView::Tool> tools;
    for (auto& tool : motion::ToolsAtWork(project, step)) {
        tools.push_back({std::move(tool.model), std::move(tool.part), tool.side});
    }
    holder.view.SetTools(tools);
    holder.changes.emplace(project, step);
    auto busy = added;
    busy.merge(holder.changes->Moving());
    holder.view.Select(busy);
    ShowProgressIn(holder, progress);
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
    holder->view.SetPixelRatio(PixelRatio());
    if (player_ && player_->Project()) {
        ShowProjectIn(*holder, *player_->Project());
        ShowStepIn(*holder, *player_->Project(), player_->Position(), player_->MissingParts(), player_->NewParts(), arrival_);
    }
    return holder;
}

void ModelItem::itemChange(ItemChange change, const ItemChangeData& data) {
    QQuickVTKItem::itemChange(change, data);
    if (change == ItemDevicePixelRatioHasChanged) {
        Change([ratio = PixelRatio()](ViewHolder& holder) { holder.view.SetPixelRatio(ratio); });
    }
}

double ModelItem::PixelRatio() const {
    return window() ? window()->effectiveDevicePixelRatio() : 1.0;
}

void ModelItem::Change(std::function<void(ViewHolder&)> change) {
    dispatch_async([change = std::move(change)](vtkRenderWindow*, vtkUserData data) {
        if (auto* holder = ViewHolder::SafeDownCast(data)) {
            change(*holder);
        }
    });
    scheduleRender();
}

void ModelItem::ShowProject() {
    if (const auto project = player_->Project()) {
        Change([project](ViewHolder& holder) { ShowProjectIn(holder, *project); });
        ShowStep();
    }
}

void ModelItem::ShowStep() {
    if (const auto project = player_->Project()) {
        Change([project, step = player_->Position(), missing = player_->MissingParts(), added = player_->NewParts(), arrival = arrival_](ViewHolder& holder) {
            ShowStepIn(holder, *project, step, missing, added, arrival);
        });
    }
}

void ModelItem::SetArrival(double arrival) {
    if (qFuzzyCompare(arrival_ + 1.0, arrival + 1.0)) {
        return;
    }
    arrival_ = arrival;
    if (player_ && player_->Project()) {
        Change([arrival](ViewHolder& holder) { ShowProgressIn(holder, arrival); });
    }
    emit arrivalChanged();
}

int ModelItem::legs() const {
    const auto project = player_ ? player_->Project() : nullptr;
    return project ? std::max(1, motion::ShapeChanges(*project, player_->Position()).Legs()) : 1;
}

void ModelItem::turn(double dx, double dy) {
    if (height() > 0.0) {
        Change([x = dx / height(), y = dy / height()](ViewHolder& holder) { holder.view.Turn(x, y); });
    }
}

void ModelItem::move(double dx, double dy) {
    if (height() > 0.0) {
        Change([x = dx / height(), y = dy / height()](ViewHolder& holder) { holder.view.Move(x, y); });
    }
}

void ModelItem::zoom(double factor) {
    Change([factor](ViewHolder& holder) { holder.view.Zoom(factor); });
}

void ModelItem::fit() {
    Change([](ViewHolder& holder) { holder.view.Fit(); });
}

void ModelItem::home() {
    Change([](ViewHolder& holder) { holder.view.LookFromFront(); });
}

void ModelItem::findPart(double x, double y) {
    const auto project = player_ ? player_->Project() : nullptr;
    if (!project || !contains(QPointF(x, y))) {
        return;
    }
    const double scale = PixelRatio();
    // VTK counts from the bottom. The answer goes through the player, because VTK's item keeps events of its own from Qt.
    Change([item = QPointer(this), player = QPointer(player_), project, across = x * scale, up = (height() - y) * scale](ViewHolder& holder) {
        const auto spot = holder.view.SpotAt(across, up);
        const auto* part = spot ? core::FindNode(project->model, spot->part) : nullptr;
        if (part && player) {
            const auto tell = [item, name = QString::fromStdString(part->name)] {
                if (item) {
                    emit item->partFound(name);
                }
            };
            QMetaObject::invokeMethod(player.data(), tell, Qt::QueuedConnection);
        }
    });
}

} // namespace instructor::tablet
