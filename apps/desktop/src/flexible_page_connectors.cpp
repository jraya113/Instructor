// How FlexiblePage lets a cable take its connectors along.

#include "flexible_page.hpp"

#include <QAction>
#include <QMenu>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace instructor::desktop {

namespace {

using core::Vec3;

struct Box {
    Vec3 low{std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
    Vec3 high{std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};

    void Add(const Vec3& p) {
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    [[nodiscard]] double Size() const { return std::hypot(high.x - low.x, high.y - low.y, high.z - low.z); }
    [[nodiscard]] double DistanceTo(const Vec3& p) const {
        const auto outside = [](double value, double from, double to) { return std::max({from - value, value - to, 0.0}); };
        return std::hypot(outside(p.x, low.x, high.x), outside(p.y, low.y, high.y), outside(p.z, low.z, high.z));
    }
};

/// Something at an end of the cable that could be its connector
struct Candidate {
    const core::Node* node = nullptr;
    double place = 0.0; // 0 at the start of the cable, and 1 at its end
    double size = 0.0;
};

/// Looks for parts and assemblies that reach the ends of a cable.
class Search {
public:
    Search(const FlexiblePage::MeshOf& meshOf, const std::string& cable, const Vec3& start, const Vec3& end, double reach)
        : meshOf_(meshOf), cable_(cable), start_(start), end_(end), reach_(reach) {}

    /// Gives the box around the node.
    Box Visit(const core::Node& node) {
        Box box;
        if (node.children.empty()) {
            for (const auto& point : meshOf_(node.id).points) {
                box.Add(point);
            }
        }
        for (const auto& child : node.children) {
            const Box inside = Visit(child);
            if (inside.low.x <= inside.high.x) {
                box.Add(inside.low);
                box.Add(inside.high);
            }
        }
        const double toStart = box.DistanceTo(start_);
        const double toEnd = box.DistanceTo(end_);
        if (box.low.x <= box.high.x && std::min(toStart, toEnd) <= reach_ && !core::IsInNode(cable_, node.id)) {
            found.push_back({&node, toStart <= toEnd ? 0.0 : 1.0, box.Size()});
        }
        return box;
    }

    std::vector<Candidate> found;

private:
    const FlexiblePage::MeshOf& meshOf_;
    const std::string& cable_;
    Vec3 start_;
    Vec3 end_;
    double reach_;
};

} // namespace

void FlexiblePage::MakeConnectorRow() {
    connectors_ = new QToolButton(this);
    connectors_->setObjectName(QStringLiteral("connectors"));
    connectors_->setPopupMode(QToolButton::InstantPopup);
    connectors_->setToolTip(tr("Stiff parts at the ends of the cable that move and turn with it"));
    connectors_->setMenu(new QMenu(connectors_));
    qobject_cast<QVBoxLayout*>(layout())->addWidget(connectors_);
    connect(connectors_->menu(), &QMenu::aboutToShow, this, &FlexiblePage::FillConnectorMenu); // Only now, because it looks at all parts
}

void FlexiblePage::FillConnectors() {
    const auto* part = Flexible();
    connectors_->setVisible(part && part->kind == core::FlexibleKind::Cable);
    connectors_->setText(part && !part->carries.empty() ? tr("Connectors (%1)").arg(part->carries.size()) : tr("Connectors"));
}

void FlexiblePage::FillConnectorMenu() {
    auto* menu = connectors_->menu();
    menu->clear();
    const auto* part = Flexible();
    if (!part) {
        return;
    }
    const auto toVec3 = [](const core::Point& p) { return Vec3{p[0], p[1], p[2]}; };
    Search search(meshOf_, part_, toVec3(part->line.front()), toVec3(part->line.back()), thickness_);
    for (const auto& node : project_->model.roots) {
        search.Visit(node);
    }
    auto& found = search.found;
    for (const auto& [id, place] : part->carries) { // Also when they are not at an end any more
        const auto* node = core::FindNode(project_->model, id);
        if (node && std::ranges::find(found, node, &Candidate::node) == found.end()) {
            found.push_back({node, place, 0.0});
        }
    }
    const auto isCarried = [part](const Candidate& each) { return part->carries.contains(each.node->id); };
    // The chosen ones first, and then small ones: a connector is smaller than the housing that it is plugged into.
    std::ranges::sort(found, [&](const auto& a, const auto& b) { return isCarried(a) != isCarried(b) ? isCarried(a) : a.size < b.size; });
    constexpr std::size_t kMost = 12;
    const auto carried = static_cast<std::size_t>(std::ranges::count_if(found, isCarried));
    found.resize(std::min(found.size(), std::max(kMost, carried)));
    for (const auto& each : found) {
        const auto name = QString::fromStdString(each.node->name).replace(QLatin1Char('&'), QStringLiteral("&&"));
        auto* action = menu->addAction(each.place < 0.5 ? tr("%1, at the start").arg(name) : tr("%1, at the end").arg(name));
        action->setCheckable(true);
        action->setChecked(isCarried(each));
        connect(action, &QAction::toggled, this, [this, id = each.node->id, place = each.place](bool isOn) { Carry(id, place, isOn); });
    }
    if (found.empty()) {
        menu->addAction(tr("No other part is at an end of this cable"))->setEnabled(false);
    }
}

void FlexiblePage::Carry(const std::string& node, double place, bool isCarried) {
    auto* part = Flexible();
    if (!part) {
        return;
    }
    if (isCarried) {
        for (auto& [id, other] : project_->flexible) {
            if (&other != part) {
                other.carries.erase(node); // A part can go with one cable only.
            }
        }
        part->carries[node] = place;
    } else {
        part->carries.erase(node);
    }
    FillConnectors();
    emit bendingChanged();
    emit edited();
}

} // namespace instructor::desktop
