// The parts of the window of FlexiblePage, and what each of them does.

#include "flexible_page.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <array>
#include <initializer_list>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr std::array kHeld{0.0, 0.5, 1.0}; // The places in the box, along the part

} // namespace

FlexiblePage::FlexiblePage(MeshOf meshOf, QWidget* parent) : QWidget(parent), meshOf_(std::move(meshOf)) {
    auto* rows = new QVBoxLayout(this);
    name_ = new QLabel(this);
    name_->setWordWrap(true);
    rows->addWidget(name_);
    MakeKindRow();
    plugHelp_ = new QLabel(tr("The plug squeezes through its hole in the step that adds it, and is wide again behind it. It comes from the side of its wider end, unless you choose another side for the part in the step."), this);
    plugHelp_->setWordWrap(true);
    rows->addWidget(plugHelp_);
    MakeConnectorRow();
    details_ = new QWidget(this);
    MakeShapeRows();
    rows->addWidget(details_, 1);
    problem_ = new QLabel(this);
    problem_->setObjectName(QStringLiteral("flexibleProblem"));
    problem_->setWordWrap(true);
    rows->addWidget(problem_);
    rows->addStretch();
    Fill();
}

void FlexiblePage::MakeKindRow() {
    kind_ = new QComboBox(this);
    kind_->setObjectName(QStringLiteral("flexibleKind"));
    kind_->addItems({tr("Does not bend"), tr("Cable, hose or tube"), tr("Sheet, such as insulation"), tr("Seal or gasket"), tr("Plug or grommet")});
    across_ = new QComboBox(this);
    across_->setObjectName(QStringLiteral("flexibleAcross"));
    across_->setToolTip(tr("The direction in which a sheet stays straight when it bends, or a plug goes through its hole"));
    across_->addItems({{}, {}, {}, {}}); // Fill gives them their names.
    smallest_ = new QDoubleSpinBox(this);
    smallest_->setObjectName(QStringLiteral("smallestRadius"));
    smallest_->setToolTip(tr("The tightest bend that is allowed, as a radius. Author says when a shape is bent more."));
    smallest_->setRange(0.0, 10000.0);
    smallest_->setDecimals(1);
    smallest_->setSuffix(tr(" mm"));
    smallest_->setSpecialValueText(tr("Not known"));
    auto* form = new QFormLayout();
    form->addRow(tr("Kind"), kind_);
    form->addRow(QString(), across_);
    form->addRow(tr("Smallest radius"), smallest_);
    qobject_cast<QVBoxLayout*>(layout())->addLayout(form);

    connect(kind_, &QComboBox::activated, this, &FlexiblePage::ChooseKind);
    connect(across_, &QComboBox::activated, this, &FlexiblePage::ChooseKind);
    connect(smallest_, &QDoubleSpinBox::valueChanged, this, [this](double radius) {
        if (auto* part = Flexible()) {
            part->smallestRadius = radius;
            ShowProblem();
            emit edited();
        }
    });
}

void FlexiblePage::MakeShapeRows() {
    auto* rows = new QVBoxLayout(details_);
    rows->setContentsMargins(0, 0, 0, 0);
    auto* help = new QLabel(tr("Shapes in this step, first to last. Drag the points of the selected one in the 3D view. With Shift, the whole shape moves."), details_);
    help->setWordWrap(true);
    rows->addWidget(help);
    shapes_ = new QListWidget(details_);
    shapes_->setObjectName(QStringLiteral("shapes"));
    shapes_->setToolTip(tr("Double-click a name to change it."));
    rows->addWidget(shapes_, 1);
    ending_ = new QLabel(tr("The part keeps the last shape after this step. To end in its place, add \"As in the model\" as the last shape."), details_);
    ending_->setObjectName(QStringLiteral("shapeEnding"));
    ending_->setWordWrap(true);
    rows->addWidget(ending_);

    const auto button = [this](const QString& text, const char* name, auto pressed) {
        auto* made = new QPushButton(text, details_);
        made->setObjectName(QLatin1String(name));
        connect(made, &QPushButton::clicked, this, pressed);
        return made;
    };
    add_ = new QToolButton(details_);
    add_->setObjectName(QStringLiteral("addShape"));
    add_->setText(tr("Add shape"));
    add_->setPopupMode(QToolButton::InstantPopup);
    add_->setMenu(new QMenu(add_));
    remove_ = button(tr("Remove"), "removeShape", [this] { RemoveShape(); });
    up_ = button(tr("Up"), "shapeUp", [this] { MoveShape(-1); });
    down_ = button(tr("Down"), "shapeDown", [this] { MoveShape(1); });
    auto* buttons = new QHBoxLayout();
    for (QWidget* widget : std::initializer_list<QWidget*>{add_, remove_, up_, down_}) {
        buttons->addWidget(widget);
    }
    buttons->addStretch();
    rows->addLayout(buttons);

    addPoint_ = button(tr("Add point"), "addPoint", [this] { AddPoint(); });
    removePoint_ = button(tr("Remove point"), "removePoint", [this] { RemovePoint(); });
    auto* points = new QHBoxLayout();
    points->addWidget(addPoint_);
    points->addWidget(removePoint_);
    points->addStretch();
    rows->addLayout(points);

    height_ = new QDoubleSpinBox(details_);
    height_->setObjectName(QStringLiteral("shapeHeight"));
    height_->setRange(10.0, 500.0);
    height_->setDecimals(0);
    height_->setSuffix(tr(" %"));
    height_->setToolTip(tr("Compared with the model. 130 % is a seal that is not squeezed yet."));
    length_ = new QDoubleSpinBox(details_);
    length_->setObjectName(QStringLiteral("shapeLength"));
    length_->setRange(10.0, 1000.0);
    length_->setDecimals(0);
    length_->setSuffix(tr(" %"));
    length_->setToolTip(tr("Compared with the model. Rubber that is stretched gets longer and thinner."));
    held_ = new QComboBox(details_);
    held_->setObjectName(QStringLiteral("shapeHeld"));
    held_->setToolTip(tr("Which place of the part leads the movement to this shape"));
    held_->addItems({tr("The start"), tr("The middle"), tr("The end")});
    auto* form = new QFormLayout();
    form->addRow(tr("Height"), height_);
    form->addRow(tr("Length"), length_);
    form->addRow(tr("Led by"), held_);
    rows->addLayout(form);

    connect(shapes_, &QListWidget::currentRowChanged, this, [this] {
        chosen_.reset();
        ShowSelected();
    });
    connect(shapes_, &QListWidget::itemChanged, this, [this](const QListWidgetItem* item) {
        auto* shapes = Shapes();
        if (const int row = shapes_->row(item); shapes && row >= 0 && row < static_cast<int>(shapes->size())) {
            (*shapes)[static_cast<std::size_t>(row)].name = item->text().trimmed().toStdString();
            emit edited();
        }
    });
    connect(height_, &QDoubleSpinBox::valueChanged, this, [this](double percent) {
        if (auto* shape = Selected()) {
            shape->squeeze = percent / 100.0;
            ShowProblem();
            emit edited();
            emit shownChanged();
        }
    });
    connect(length_, &QDoubleSpinBox::valueChanged, this, &FlexiblePage::SetLength);
    connect(held_, &QComboBox::activated, this, [this](int index) {
        if (auto* shape = Selected()) {
            shape->held = kHeld[static_cast<std::size_t>(index)];
            emit edited();
        }
    });
}

} // namespace instructor::desktop
