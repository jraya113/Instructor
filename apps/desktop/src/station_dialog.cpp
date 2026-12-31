#include "station_dialog.hpp"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace instructor::desktop {

namespace {

constexpr int kIdRole = Qt::UserRole;

std::string IdOf(const QTreeWidgetItem& item) {
    return item.data(0, kIdRole).toString().toStdString();
}

std::string NameOf(const QTreeWidgetItem& item) {
    return item.text(0).trimmed().toStdString();
}

} // namespace

StationDialog::StationDialog(const std::vector<core::Station>& stations, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Work stations"));
    auto* rows = new QVBoxLayout(this);
    auto* help = new QLabel(tr("Add a place for each person who works at a station at the same time, such as \"Left side\". Double-click a name to change it."), this);
    help->setWordWrap(true);
    rows->addWidget(help);
    tree_ = new QTreeWidget(this);
    tree_->setObjectName(QStringLiteral("stationTree"));
    tree_->setHeaderHidden(true);
    rows->addWidget(tree_, 1);

    auto* addStation = new QPushButton(tr("Add station"), this);
    addStation->setObjectName(QStringLiteral("addStation"));
    addPlace_ = new QPushButton(tr("Add place"), this);
    addPlace_->setObjectName(QStringLiteral("addPlace"));
    remove_ = new QPushButton(tr("Remove"), this);
    auto* buttons = new QHBoxLayout();
    for (auto* button : {addStation, addPlace_, remove_}) {
        button->setAutoDefault(false); // Enter ends the editing of a name, and must not add another one.
        buttons->addWidget(button);
    }
    buttons->addStretch();
    rows->addLayout(buttons);
    auto* end = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    rows->addWidget(end);
    resize(460, 420);

    for (const auto& station : stations) {
        auto* item = Add(nullptr, QString::fromStdString(station.id), QString::fromStdString(station.name));
        for (const auto& place : station.places) {
            Add(item, QString::fromStdString(place.id), QString::fromStdString(place.name));
        }
    }
    connect(addStation, &QPushButton::clicked, this, &StationDialog::AddStation);
    connect(addPlace_, &QPushButton::clicked, this, &StationDialog::AddPlace);
    connect(remove_, &QPushButton::clicked, this, [this] {
        delete tree_->currentItem();
        UpdateButtons();
    });
    connect(tree_, &QTreeWidget::currentItemChanged, this, &StationDialog::UpdateButtons);
    connect(end, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(end, &QDialogButtonBox::rejected, this, &QDialog::reject);
    UpdateButtons();
}

QTreeWidgetItem* StationDialog::Add(QTreeWidgetItem* station, const QString& id, const QString& name) {
    auto* item = station ? new QTreeWidgetItem(station) : new QTreeWidgetItem(tree_);
    item->setText(0, name);
    item->setData(0, kIdRole, id);
    item->setFlags(item->flags() | Qt::ItemIsEditable);
    if (station) {
        station->setExpanded(true);
    }
    return item;
}

void StationDialog::AddStation() {
    auto* item = Add(nullptr, QString::fromStdString(core::RandomId()), tr("Station %1").arg(tree_->topLevelItemCount() + 1));
    tree_->setCurrentItem(item);
    tree_->editItem(item);
}

void StationDialog::AddPlace() {
    auto* current = tree_->currentItem();
    if (!current) {
        return;
    }
    auto* station = current->parent() ? current->parent() : current;
    auto* item = Add(station, QString::fromStdString(core::RandomId()), tr("Place %1").arg(station->childCount() + 1));
    tree_->setCurrentItem(item);
    tree_->editItem(item);
}

void StationDialog::UpdateButtons() {
    addPlace_->setEnabled(tree_->currentItem() != nullptr);
    remove_->setEnabled(tree_->currentItem() != nullptr);
}

std::vector<core::Station> StationDialog::Stations() const {
    std::vector<core::Station> stations;
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        const auto& item = *tree_->topLevelItem(i);
        core::Station station{IdOf(item), NameOf(item), {}};
        for (int j = 0; j < item.childCount(); ++j) {
            if (const auto name = NameOf(*item.child(j)); !name.empty()) {
                station.places.push_back({IdOf(*item.child(j)), name});
            }
        }
        if (!station.name.empty()) {
            stations.push_back(std::move(station));
        }
    }
    return stations;
}

} // namespace instructor::desktop
