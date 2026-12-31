#pragma once

#include "instructor/checklists/records.hpp"
#include "instructor/core/project.hpp"

#include <QWidget>

#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace instructor::desktop {

/// Shows the finished checklists of a shop, and exports them for a spreadsheet. Nobody can change them.
class RecordsPage final : public QWidget {
    Q_OBJECT

public:
    /// The names of the stations come from the instruction that is open.
    RecordsPage(std::vector<core::Station> stations, QWidget* parent);

    void SetRecords(checklists::FoundRecords found);
    /// Those that the search leaves
    [[nodiscard]] std::vector<checklists::Record> Shown() const;
    /// Gives what went wrong, or nothing.
    [[nodiscard]] QString ExportTo(const QString& path) const;

private:
    void ShowList();
    void ShowLines(); // Of the selected record
    void AskWhereToExport();
    [[nodiscard]] QString StationOf(const checklists::Record& record) const;
    [[nodiscard]] bool Matches(const checklists::Record& record, const QString& word) const;

    std::vector<core::Station> stations_;
    std::vector<checklists::Record> records_;
    std::vector<std::size_t> shown_;
    QLineEdit* search_ = nullptr;
    QTreeWidget* list_ = nullptr;
    QTreeWidget* lines_ = nullptr;
    QLabel* problems_ = nullptr;
    QPushButton* export_ = nullptr;
};

} // namespace instructor::desktop
