#include "model_tree.hpp"

#include "instructor/core/project.hpp"

#include <QSignalBlocker>
#include <QTreeWidgetItemIterator>

#include <algorithm>

namespace instructor::desktop {

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr int kNameRole = Qt::UserRole + 1;

QTreeWidgetItem* MakeItem(const core::Node& node) {
    auto* item = new QTreeWidgetItem({QString::fromStdString(node.name)});
    item->setData(0, kNameRole, item->text(0));
    item->setData(0, kIdRole, QString::fromStdString(node.id));
    item->setToolTip(0, item->text(0));
    for (const auto& child : node.children) {
        item->addChild(MakeItem(child));
    }
    // Qt then keeps the boxes of an assembly and its parts in step.
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable | (node.IsAssembly() ? Qt::ItemIsAutoTristate : Qt::NoItemFlags));
    item->setCheckState(0, Qt::Checked);
    return item;
}

} // namespace

ModelTree::ModelTree(QWidget* parent) : QTreeWidget(parent) {
    setHeaderHidden(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setUniformRowHeights(true); // Keeps large assemblies fast
    connect(this, &QTreeWidget::itemChanged, this, [this](const QTreeWidgetItem* item) {
        if (item->childCount() == 0) { // Assemblies follow from their parts.
            emit shownChanged(item->data(0, kIdRole).toString(), item->checkState(0) == Qt::Checked);
        }
    });
}

void ModelTree::SetModel(const core::Model& model) {
    const QSignalBlocker quiet(this);
    clear();
    for (const auto& root : model.roots) {
        addTopLevelItem(MakeItem(root));
    }
    expandToDepth(1);
    ShowFixtures(model);
}

void ModelTree::ShowFixtures(const core::Model& model) {
    const QSignalBlocker quiet(this); // Otherwise Qt would report each name as a change.
    fixtures_ = model.fixtures;
    for (QTreeWidgetItemIterator it(this); *it; ++it) {
        Label(**it);
    }
}

void ModelTree::ShowSight(const std::set<std::string>& hidden, const std::set<std::string>& seeThrough) {
    if (hidden == hiddenInStep_ && seeThrough == seeThroughInStep_) {
        return; // The usual case, also while the author types
    }
    const QSignalBlocker quiet(this);
    hiddenInStep_ = hidden;
    seeThroughInStep_ = seeThrough;
    for (QTreeWidgetItemIterator it(this); *it; ++it) {
        Label(**it);
    }
}

void ModelTree::Label(QTreeWidgetItem& item) const {
    const auto id = item.data(0, kIdRole).toString().toStdString();
    const auto name = item.data(0, kNameRole).toString();
    const auto isIn = [&id](const auto& ids) { return std::ranges::any_of(ids, [&id](const auto& other) { return core::IsInNode(id, other); }); };
    const bool isInFixture = isIn(fixtures_);
    const bool isHidden = isIn(hiddenInStep_);
    const bool isSeeThrough = isIn(seeThroughInStep_);
    QString text = fixtures_.contains(id) ? tr("%1 (fixture)").arg(name) : name;
    if (hiddenInStep_.contains(id)) {
        text = tr("%1 (hidden in this step)").arg(text);
    } else if (seeThroughInStep_.contains(id)) {
        text = tr("%1 (see-through in this step)").arg(text);
    }
    item.setText(0, text);
    item.setForeground(0, isHidden || isSeeThrough ? palette().brush(QPalette::PlaceholderText) : QBrush());
    item.setToolTip(0, isInFixture ? tr("%1, an assembly fixture and no part of the product").arg(text) : text);
    auto font = item.font(0);
    if (font.italic() != isInFixture) {
        font.setItalic(isInFixture);
        item.setFont(0, font);
    }
}

void ModelTree::SetPart(const core::Node& part) {
    const QSignalBlocker quiet(this);
    if (auto* item = ItemOf(QString::fromStdString(part.id))) {
        item->setData(0, kNameRole, QString::fromStdString(part.name));
        Label(*item);
    } else {
        auto* added = MakeItem(part);
        addTopLevelItem(added);
        Label(*added);
    }
}

void ModelTree::RemovePart(const QString& id) {
    delete ItemOf(id); // Qt takes it out of the tree, and also out of the selection.
}

QStringList ModelTree::TopIds() const {
    QStringList ids;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        ids << topLevelItem(i)->data(0, kIdRole).toString();
    }
    return ids;
}

std::set<std::string> ModelTree::SelectedIds() const {
    std::set<std::string> ids;
    for (const auto* item : selectedItems()) {
        ids.insert(item->data(0, kIdRole).toString().toStdString());
    }
    return ids;
}

void ModelTree::SelectId(const QString& id) {
    auto* item = ItemOf(id);
    setCurrentItem(item);
    if (item) {
        scrollToItem(item);
    } else {
        clearSelection();
    }
}

void ModelTree::SetShown(const QString& id, bool shown) {
    if (auto* item = ItemOf(id)) {
        item->setCheckState(0, shown ? Qt::Checked : Qt::Unchecked);
    }
}

void ModelTree::ShowAll() {
    for (int i = 0; i < topLevelItemCount(); ++i) {
        topLevelItem(i)->setCheckState(0, Qt::Checked);
    }
}

QTreeWidgetItem* ModelTree::ItemOf(const QString& id) const {
    for (QTreeWidgetItemIterator it(const_cast<ModelTree*>(this)); *it; ++it) {
        if ((*it)->data(0, kIdRole).toString() == id) {
            return *it;
        }
    }
    return nullptr;
}

} // namespace instructor::desktop
