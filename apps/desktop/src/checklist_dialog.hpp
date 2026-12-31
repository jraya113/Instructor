#pragma once

#include "instructor/checklists/records.hpp"
#include "instructor/checklists/shop.hpp"
#include "instructor/core/project.hpp"

#include <QDialog>
#include <QFutureWatcher>

#include <filesystem>
#include <vector>

class QDialogButtonBox;
class QLabel;
class QTabWidget;

namespace instructor::desktop {

class ChecklistEditor;
class GageTable;
class RecordsPage;

/// Edits the checklists before and after each unit, which are part of the instruction.
class ChecklistDialog final : public QDialog {
    Q_OBJECT

public:
    ChecklistDialog(const core::Project& project, QWidget* parent);
    [[nodiscard]] std::vector<core::Checklist> Checklists() const;

private:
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
