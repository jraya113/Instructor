#pragma once

#include "instructor/checklists/gages.hpp"
#include "instructor/core/result.hpp"

#include <QWidget>

class QTableWidget;

namespace instructor::desktop {

/// Edits the shop's list of gages, torque wrenches and other tools that are calibrated.
class GageTable final : public QWidget {
    Q_OBJECT

public:
    explicit GageTable(QWidget* parent);

    void SetGages(const checklists::GageList& list);
    /// Fails for a gage without an ID, or an ID that is there twice.
    [[nodiscard]] core::Result<checklists::GageList> Gages() const;
    void AddGage(const checklists::Gage& gage);

private:
    void ShowState(int row); // Whether its calibration is due

    checklists::GageList list_; // As it was given
    QTableWidget* table_ = nullptr;
};

} // namespace instructor::desktop
