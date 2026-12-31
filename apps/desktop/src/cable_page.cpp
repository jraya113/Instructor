#include "cable_page.hpp"

#include "drag_route.hpp"
#include "instructor/flexible/drawn_cable.hpp"
#include "instructor/flexible/line.hpp"

#include <QColorDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <iterator>
#include <utility>

namespace instructor::desktop {

namespace {

using core::Vec3;

constexpr int kIdRole = Qt::UserRole;
constexpr double kUsualThickness = 6.0; // In millimeters
constexpr core::Color kUsualColor{0.16, 0.17, 0.20};

QColor ToQColor(const core::Color& color) {
    return QColor::fromRgbF(static_cast<float>(color.r), static_cast<float>(color.g), static_cast<float>(color.b));
}

} // namespace

CablePage::CablePage(QWidget* parent) : QWidget(parent), color_(kUsualColor) {
    auto* rows = new QVBoxLayout(this);
    auto* help = new QLabel(tr("Draw cables and hoses that the model leaves out. Each becomes a part that you can add to a step and bend there."), this);
    help->setWordWrap(true);
    rows->addWidget(help);
    MakeList();
    details_ = new QWidget(this);
    auto* details = new QVBoxLayout(details_);
    details->setContentsMargins(0, 0, 0, 0);
    MakeValues();
    MakePointButtons();
    rows->addWidget(details_);
    state_ = new QLabel(this);
    state_->setObjectName(QStringLiteral("cableState"));
    state_->setWordWrap(true);
    rows->addWidget(state_);
    rows->addStretch();
    now_.diameter = kUsualThickness;
    Fill();
}

void CablePage::MakeList() {
    cables_ = new QListWidget(this);
    cables_->setObjectName(QStringLiteral("cables"));
    cables_->setToolTip(tr("Double-click a name to change it."));
    auto* add = new QPushButton(tr("New cable"), this);
    add->setObjectName(QStringLiteral("newCable"));
    remove_ = new QPushButton(tr("Remove cable"), this);
    remove_->setObjectName(QStringLiteral("removeCable"));
    remove_->setToolTip(tr("Also takes it out of the steps"));
    auto* buttons = new QHBoxLayout();
    buttons->addWidget(add);
    buttons->addWidget(remove_);
    buttons->addStretch();
    auto* rows = qobject_cast<QVBoxLayout*>(layout());
    rows->addWidget(cables_, 1);
    rows->addLayout(buttons);

    connect(add, &QPushButton::clicked, this, &CablePage::NewCable);
    connect(remove_, &QPushButton::clicked, this, &CablePage::RemoveCable);
    connect(cables_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (const auto* item = cables_->item(row)) {
            const QString id = item->data(kIdRole).toString();
            ShowCable(id.toStdString());
            emit chosen(id);
        }
    });
    connect(cables_, &QListWidget::itemChanged, this, [this](const QListWidgetItem* item) { Rename(cables_->row(item)); });
}

void CablePage::MakeValues() {
    thickness_ = new QDoubleSpinBox(details_);
    thickness_->setObjectName(QStringLiteral("cableThickness"));
    thickness_->setRange(0.5, 500.0);
    thickness_->setDecimals(1);
    thickness_->setSuffix(tr(" mm"));
    thickness_->setKeyboardTracking(false); // "12" is not first a cable of 1 mm.
    colorButton_ = new QPushButton(tr("Choose..."), details_);
    colorButton_->setObjectName(QStringLiteral("cableColor"));
    auto* form = new QFormLayout();
    form->addRow(tr("Thickness"), thickness_);
    form->addRow(tr("Color"), colorButton_);
    qobject_cast<QVBoxLayout*>(details_->layout())->addLayout(form);

    connect(thickness_, &QDoubleSpinBox::valueChanged, this, [this](double thickness) {
        now_.diameter = thickness;
        if (Apply()) {
            emit edited();
        }
        emit pointsChanged();
    });
    connect(colorButton_, &QPushButton::clicked, this, &CablePage::ChooseColor);
}

void CablePage::MakePointButtons() {
    const auto button = [this](const QString& text, const char* name) {
        auto* made = new QPushButton(text, details_);
        made->setObjectName(QLatin1String(name));
        return made;
    };
    draw_ = button(tr("Draw by clicking"), "drawCable");
    draw_->setCheckable(true);
    draw_->setToolTip(tr("Each click in the 3D view adds a point at the end of the cable"));
    addPoint_ = button(tr("Add point"), "addCablePoint");
    addPoint_->setToolTip(tr("Behind the chosen point, halfway to the next"));
    removePoint_ = button(tr("Remove point"), "removeCablePoint");
    auto* buttons = new QHBoxLayout();
    for (auto* each : {draw_, addPoint_, removePoint_}) {
        buttons->addWidget(each);
    }
    buttons->addStretch();
    qobject_cast<QVBoxLayout*>(details_->layout())->addLayout(buttons);

    connect(draw_, &QPushButton::toggled, this, [this](bool isDrawing) {
        draw_->setText(isDrawing ? tr("Stop drawing") : tr("Draw by clicking")); // Some styles hardly show a pressed button.
        if (!isDrawing && cable_.empty()) {
            now_.route.clear(); // One point alone is no cable.
            chosen_.reset();
        }
        ShowState();
        emit pointsChanged();
    });
    connect(addPoint_, &QPushButton::clicked, this, &CablePage::AddPoint);
    connect(removePoint_, &QPushButton::clicked, this, &CablePage::RemovePoint);
}

core::Node* CablePage::Node() const {
    if (!project_ || cable_.empty()) {
        return nullptr;
    }
    const auto found = std::ranges::find(project_->model.roots, cable_, &core::Node::id);
    return found == project_->model.roots.end() ? nullptr : &*found;
}

void CablePage::SetProject(core::Project* project) {
    StopDrawing();
    project_ = project;
    cable_.clear();
    now_.route.clear();
    chosen_.reset();
    Fill();
}

void CablePage::ShowCable(const std::string& id) {
    const auto cables = project_ ? flexible::DrawnCablesIn(*project_) : std::vector<std::string>();
    const std::string wanted = std::ranges::find(cables, id) == cables.end() ? std::string() : id;
    if (wanted == cable_ && !(wanted.empty() && IsDrawing())) {
        return;
    }
    StopDrawing(); // Of the cable before
    cable_ = wanted;
    now_.route.clear();
    chosen_.reset();
    failure_.clear();
    if (const auto* node = Node()) {
        now_ = *project_->flexible.at(cable_).drawn;
        color_ = node->color.value_or(kUsualColor);
    }
    Fill();
    emit pointsChanged();
}

void CablePage::ShowAgain() {
    StopDrawing();
    failure_.clear();
    if (const auto* node = Node()) {
        now_ = *project_->flexible.at(cable_).drawn;
        color_ = node->color.value_or(kUsualColor);
        chosen_ = chosen_ && *chosen_ < now_.route.size() ? chosen_ : std::nullopt;
    } else {
        cable_.clear();
        now_.route.clear();
        chosen_.reset();
    }
    Fill();
    emit pointsChanged();
}

std::optional<CablePage::Drawn> CablePage::Drawing() const {
    return IsDrawing() ? std::optional(Drawn{cable_, now_}) : std::nullopt;
}

void CablePage::GoOnDrawing(const std::string& id, const core::DrawnCable& before) {
    ShowCable(id); // None when it is gone
    if (cable_.empty()) {
        now_ = before;
        now_.route.resize(std::min<std::size_t>(now_.route.size(), 1));
    }
    chosen_ = now_.route.empty() ? std::nullopt : std::optional(now_.route.size() - 1);
    draw_->setChecked(true);
    Fill();
    emit pointsChanged();
}

bool CablePage::TakeBackFirstPoint() {
    if (!IsDrawing() || !cable_.empty() || now_.route.size() != 1) {
        return false;
    }
    now_.route.clear();
    chosen_.reset();
    ShowState();
    emit pointsChanged();
    return true;
}

void CablePage::NewCable() {
    if (!project_) {
        return;
    }
    emit chosen({}); // Nothing else is selected while the author draws.
    ShowCable({});
    failure_.clear();
    draw_->setChecked(true); // The thickness and the color stay as they were, because cables often come in groups.
    Fill();
}

void CablePage::RemoveCable() {
    if (!Node()) {
        return;
    }
    const std::string id = std::exchange(cable_, {});
    StopDrawing();
    now_.route.clear();
    chosen_.reset();
    flexible::RemoveCable(*project_, id);
    Fill();
    emit cablesChanged();
    emit pointsChanged();
    emit edited();
}

bool CablePage::IsDrawing() const {
    return draw_->isChecked();
}

void CablePage::StopDrawing() {
    draw_->setChecked(false);
}

void CablePage::AddPlace(const Vec3& place, const Vec3& outward) {
    if (!project_ || !IsDrawing()) {
        return;
    }
    const double off = now_.diameter / 2.0;
    const Vec3 point{place.x + outward.x * off, place.y + outward.y * off, place.z + outward.z * off};
    if (!now_.route.empty() && flexible::LengthOf({Vec3Of(now_.route.back()), point}) < off) {
        return; // The second half of a double click
    }
    now_.route.push_back(PointOf(point));
    chosen_ = now_.route.size() - 1;
    if (Apply()) {
        emit edited();
    }
    emit pointsChanged();
}

bool CablePage::Apply() {
    failure_.clear();
    const bool isNew = cable_.empty();
    if (!project_ || now_.route.size() < 2) {
        ShowState();
        return false;
    }
    if (isNew) {
        const auto name = tr("Cable %1").arg(flexible::DrawnCablesIn(*project_).size() + 1);
        const auto added = flexible::AddCable(*project_, name.toStdString(), color_, now_);
        cable_ = added.value;
        failure_ = QString::fromStdString(added.error);
    } else {
        failure_ = QString::fromStdString(flexible::ChangeCable(*project_, cable_, now_));
    }
    ShowState();
    if (!failure_.isEmpty()) {
        return false;
    }
    const auto id = QString::fromStdString(cable_);
    emit cableChanged(id);
    if (isNew) {
        FillList();
        emit cablesChanged();
        emit chosen(id);
    }
    return true;
}

void CablePage::Fill() {
    FillList();
    {
        const QSignalBlocker quiet(thickness_);
        thickness_->setValue(now_.diameter);
    }
    QPixmap color(16, 16);
    color.fill(ToQColor(color_));
    colorButton_->setIcon(color);
    ShowState();
}

void CablePage::FillList() {
    const QSignalBlocker quiet(cables_);
    cables_->clear();
    for (const auto& id : project_ ? flexible::DrawnCablesIn(*project_) : std::vector<std::string>()) {
        auto* item = new QListWidgetItem(QString::fromStdString(core::FindNode(project_->model, id)->name), cables_);
        item->setData(kIdRole, QString::fromStdString(id));
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        if (id == cable_) {
            cables_->setCurrentItem(item);
        }
    }
}

void CablePage::ShowState() {
    const std::size_t points = now_.route.size();
    details_->setEnabled(!cable_.empty() || IsDrawing());
    remove_->setEnabled(!cable_.empty());
    addPoint_->setEnabled(points >= 2);
    removePoint_->setEnabled(chosen_ && points > 2);
    QStringList lines;
    if (IsDrawing()) {
        lines << (points == 0 ? tr("Click on the model where the cable begins.")
                              : tr("Click where the cable goes next. Click \"Stop drawing\" when it is complete."));
    } else if (points >= 2) {
        lines << tr("Drag the points in the 3D view. With Shift, the whole cable moves.");
    }
    if (points >= 2) {
        lines << tr("Length: %1 mm").arg(flexible::LengthOf(flexible::WayOf(now_)), 0, 'f', 0);
        if (const auto problem = Problem(); !problem.isEmpty()) {
            lines << problem;
        }
    }
    state_->setText(lines.join(QLatin1Char('\n')));
}

QString CablePage::Problem() const {
    if (!failure_.isEmpty()) {
        return failure_;
    }
    const auto way = flexible::WayOf(now_);
    constexpr int kPieces = 200;
    const double radius = flexible::TightestBend(flexible::Evenly(way, kPieces, flexible::LengthOf(way)));
    constexpr double kDoubt = 0.9; // See TightestBend
    const auto part = project_->flexible.find(cable_);
    if (const double smallest = part == project_->flexible.end() ? 0.0 : part->second.smallestRadius; radius < kDoubt * smallest) {
        return tr("The cable has a bend of %1 mm. At least %2 mm are allowed.").arg(radius, 0, 'f', 0).arg(smallest, 0, 'f', 0);
    }
    if (radius < kDoubt * now_.diameter / 2.0) { // The inner side of the bend would fold.
        return tr("The cable has a bend that is too tight for its thickness. Move the points there apart, or remove one.");
    }
    return {};
}

void CablePage::ChooseColor() {
    const QColor color = QColorDialog::getColor(ToQColor(color_), this, tr("Color of the cable"));
    if (!color.isValid()) {
        return; // The author closed the window.
    }
    color_ = {color.redF(), color.greenF(), color.blueF()};
    if (auto* node = Node()) {
        node->color = color_;
        emit cableChanged(QString::fromStdString(cable_));
        emit edited();
    }
    Fill();
}

void CablePage::Rename(int row) {
    auto* item = cables_->item(row);
    auto& roots = project_->model.roots;
    const auto node = std::ranges::find(roots, item->data(kIdRole).toString().toStdString(), &core::Node::id);
    const auto name = item->text().trimmed().toStdString();
    if (node == roots.end() || name == node->name) {
        return;
    }
    if (name.empty()) {
        const QSignalBlocker quiet(cables_);
        item->setText(QString::fromStdString(node->name));
        return;
    }
    node->name = name;
    emit cablesChanged();
    emit edited();
}

std::vector<Vec3> CablePage::Points() const {
    std::vector<Vec3> points;
    std::ranges::transform(now_.route, std::back_inserter(points), Vec3Of);
    return points;
}

double CablePage::PointSize() const {
    return 0.65 * now_.diameter;
}

void CablePage::ChoosePoint(std::size_t point) {
    if (point < now_.route.size()) {
        chosen_ = point;
        ShowState();
        emit pointsChanged();
    }
}

void CablePage::MovePoint(std::size_t point, const Vec3& to, bool all) {
    if (point >= now_.route.size()) {
        return;
    }
    chosen_ = point;
    MovePointTo(now_.route, point, to, all);
    Apply();
    emit pointsChanged();
}

void CablePage::EndMove() {
    if (!cable_.empty()) {
        emit edited();
    }
}

void CablePage::AddPoint() {
    if (now_.route.size() >= 2) {
        chosen_ = AddPointBetween(now_.route, chosen_);
        if (Apply()) {
            emit edited();
        }
        emit pointsChanged();
    }
}

void CablePage::RemovePoint() {
    if (!chosen_ || now_.route.size() <= 2) {
        return;
    }
    now_.route.erase(now_.route.begin() + static_cast<std::ptrdiff_t>(*chosen_));
    chosen_.reset();
    if (Apply()) {
        emit edited();
    }
    emit pointsChanged();
}

} // namespace instructor::desktop
