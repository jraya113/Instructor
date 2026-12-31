#pragma once

#include "instructor/checklists/records.hpp"
#include "instructor/checklists/shop.hpp"
#include "instructor/core/project.hpp"

#include <QDialog>
#include <QFutureWatcher>

#include <filesystem>
#include <vector>

class QCheckBox;
class QDialogButtonBox;
class QLabel;
class QTabWidget;

namespace instructor::desktop {

class ChecklistEditor;
class GageTable;
class RecordsPage;

/// Chooses the checklists of an instruction. All are optional: those of the shop for a shift, and its own for each unit.
class ChecklistDialog final : public QDialog {
    Q_OBJECT

public:
    ChecklistDialog(const core::Project& project, QWidget* parent);
    [[nodiscard]] std::vector<core::Checklist> Checklists() const;
    [[nodiscard]] core::ShiftChecklists Shifts() const;

private:
    QCheckBox* atStart_ = nullptr;
    QCheckBox* atEnd_ = nullptr;
    ChecklistEditor* editor_ = nullptr;
};

/// Edits what is in the shop folder: the checklists of a shift and the gage list. Shows the records.
class ShopDialog final : public QDialog {
    Q_OBJECT

public:
    ShopDialog(const std::vector<core::Station>& stations, QWidget* parent);
    ~ShopDialog() override;

    void SetFolder(const QString& folder); // Remembers it, and reads it in the background
    void WaitUntilRead();
    /// Gives what went wrong, or nothing.
    [[nodiscard]] QString Save();
    void accept() override; // Saves. Stays open when that fails

private:
    struct Content {
        checklists::Shop shop;
        checklists::FoundRecords records;
    };

    void ChooseFolder();
    void Show(const Content& content);

    std::filesystem::path folder_;
    checklists::Shop shop_; // As it was read
    QFutureWatcher<Content> reading_;
    QLabel* where_ = nullptr;
    QLabel* problem_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    ChecklistEditor* checklists_ = nullptr;
    GageTable* gages_ = nullptr;
    RecordsPage* records_ = nullptr;
    QDialogButtonBox* end_ = nullptr;
};

} // namespace instructor::desktop
