#pragma once

#include "instructor/core/checklist.hpp"
#include "instructor/core/project.hpp"

#include <QWidget>

#include <vector>

class QComboBox;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace instructor::desktop {

/// Edits checklists: those of an instruction, or those of a shop.
class ChecklistEditor final : public QWidget {
    Q_OBJECT

public:
    /// `moments` are those that a checklist here can be for. It can belong to some of the stations.
    ChecklistEditor(std::vector<core::When> moments, std::vector<core::Station> stations, QWidget* parent);

    void SetChecklists(std::vector<core::Checklist> checklists);
    [[nodiscard]] const std::vector<core::Checklist>& Checklists() const { return checklists_; }

    /// A copy that can be changed, of a standard checklist or another one.
    void AddCopy(const core::Checklist& checklist);
    void AddEmpty();
    /// To the checklist that is shown
    void AddQuestion(const core::Question& question);

private:
    void MakeList();
    void MakeDetails();
    void FillAddMenu();
    void Add(core::Checklist checklist);
    [[nodiscard]] core::Checklist* Current();
    void FillList(int current);
    void ShowCurrent();
    void ShowQuestions(int current);
    void FillStationMenu();
    void SetStation(const std::string& id, bool isFor);
    void RemoveChecklist();
    void EditQuestion(); // Asks. So does the next one.
    void AskForNewQuestion();
    void SetStops(QTreeWidgetItem& item); // As its tick says
    void RemoveQuestion();
    void MoveQuestion(int by);
    void UpdateButtons();

    std::vector<core::When> moments_;
    std::vector<core::Station> stations_;
    std::vector<core::Checklist> checklists_;
    QListWidget* list_ = nullptr;
    QWidget* details_ = nullptr;
    QLineEdit* title_ = nullptr;
    QComboBox* when_ = nullptr;
    QToolButton* where_ = nullptr;
    QTreeWidget* questions_ = nullptr;
    QMenu* add_ = nullptr;
    QPushButton* remove_ = nullptr;
    QPushButton* edit_ = nullptr;
    QPushButton* removeQuestion_ = nullptr;
    QPushButton* up_ = nullptr;
    QPushButton* down_ = nullptr;
};

} // namespace instructor::desktop
