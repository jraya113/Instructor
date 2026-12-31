#pragma once

#include "instructor/core/model.hpp"

#include <QString>
#include <QStringList>
#include <QTreeWidget>

#include <set>
#include <string>

namespace instructor::desktop {

/// The assembly tree. The box beside a name shows or hides the part. Fixtures are in italics, and
/// parts that the current step hides or makes see-through are gray.
class ModelTree final : public QTreeWidget {
    Q_OBJECT

public:
    explicit ModelTree(QWidget* parent = nullptr);

    void SetModel(const core::Model& model);
    /// Adds a part at the top, or gives it another name when it is there. The other boxes stay as they are.
    void SetPart(const core::Node& part);
    /// Shows which parts are assembly fixtures. SetModel does this too.
    void ShowFixtures(const core::Model& model);
    /// Shows what the current step hides and makes see-through, by the IDs of parts and assemblies.
    void ShowSight(const std::set<std::string>& hidden, const std::set<std::string>& seeThrough);
    void RemovePart(const QString& id); // One at the top
    [[nodiscard]] QStringList TopIds() const;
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
    void Label(QTreeWidgetItem& item) const; // With its name, and what it is

    std::set<std::string> fixtures_;
    std::set<std::string> hiddenInStep_;
    std::set<std::string> seeThroughInStep_;
};

} // namespace instructor::desktop
