#pragma once

#include "instructor/core/model.hpp"

#include <QString>
#include <QTreeWidget>

#include <set>
#include <string>

namespace instructor::desktop {

/// The assembly tree. The box beside a name shows or hides the part.
class ModelTree final : public QTreeWidget {
    Q_OBJECT

public:
    explicit ModelTree(QWidget* parent = nullptr);

    void SetModel(const core::Model& model);
    [[nodiscard]] std::set<std::string> SelectedIds() const;
    /// Selects this node alone, or nothing when there is no such node.
    void SelectId(const QString& id);
    /// Also emits `shownChanged` for each node that changes.
    void SetShown(const QString& id, bool shown);
    void ShowAll();

signals:
    void shownChanged(const QString& id, bool shown);

private:
    [[nodiscard]] QTreeWidgetItem* ItemOf(const QString& id) const;
};

} // namespace instructor::desktop
