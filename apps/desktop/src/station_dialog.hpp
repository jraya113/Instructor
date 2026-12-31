#pragma once

#include "instructor/core/project.hpp"

#include <QDialog>

#include <vector>

class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace instructor::desktop {

/// Edits the work stations of a project, and the places where people work there.
class StationDialog final : public QDialog {
    Q_OBJECT

public:
    StationDialog(const std::vector<core::Station>& stations, QWidget* parent);

    /// As they are now. Those without a name are left out.
    [[nodiscard]] std::vector<core::Station> Stations() const;

    void AddStation();
    void AddPlace(); // To the selected station

private:
    QTreeWidgetItem* Add(QTreeWidgetItem* station, const QString& id, const QString& name);
    void UpdateButtons();

    QTreeWidget* tree_ = nullptr; // Stations, with their places below them
    QPushButton* addPlace_ = nullptr;
    QPushButton* remove_ = nullptr;
};

} // namespace instructor::desktop
