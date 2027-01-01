#pragma once

#include "instructor/core/history.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/project_file.hpp"
#include "instructor/core/result.hpp"
#include "instructor/core/step_sight.hpp"
#include "instructor/motion/shape_changes.hpp"
#include "instructor/publish/publish.hpp"
#include "instructor/voice/commands.hpp"
#include "pdf_dialog.hpp"
#include "voice_control.hpp"

#include <QFutureWatcher>
#include <QImage>
#include <QMainWindow>
#include <QVariantAnimation>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

class QAction;
class QDockWidget;
class QLabel;
class QLineEdit;
class QMenu;
class QSlider;

namespace instructor::cad {
struct ModelCheck;
}

namespace instructor::desktop {

class AssistantConnection;
class AssistantDialog;
class CablePage;
class FeedbackPage;
class FlexiblePage;
class ManualWindow;
class ModelTree;
class KeptCopy;
class Preview;
class Recovery;
class StepEditor;
class ViewWidget;
class VoiceBar;

/// The window of the desktop app.
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    /// Reads a project or a model in the background, and then shows it or says why that is not possible.
    /// A model starts a new project.
    /// `tell` gets what went wrong, or nothing, in place of the user when something goes wrong.
    /// `isCopy` is for a model in a temporary file, which the instruction should not be linked to.
    /// `document` names one of the models of a file with several. Without it the user is asked, unless there is a `tell`.
    void OpenFile(const QString& path, std::function<void(const QString& problem)> tell = {}, bool isCopy = false,
                  const std::optional<std::string>& document = {});
    /// `file` is where the project is saved. Empty for a new one.
    void ShowProject(core::Project project, const QString& file);
    /// Gives what went wrong, or nothing.
    QString SaveTo(const QString& path);

    [[nodiscard]] const core::Project& Project() const { return project_; }
    /// Where the project is saved. Empty for a new one
    [[nodiscard]] QString File() const { return file_; }
    /// True when someone else has written the file since it was opened or saved here. Another path to the model file does
    /// not count, and is taken over.
    [[nodiscard]] bool HasChangedOnDisk();
    /// Reads the model file in the background, and offers the new model when its parts have changed. `wasAsked` also tells
    /// the user when all is the same. See docs/model_link.md.
    void CheckModelFile(bool wasAsked);
    /// Links the instruction to another model file, and compares with it.
    void LinkModelTo(const QString& path);
    /// The current step with its text, and the model as it is in that step. Empty without a step.
    [[nodiscard]] QImage StepPicture();
    /// The model as it is in each of these steps, with the new parts of the step in blue, as Operator shows it.
    /// `andFinished` adds one more of the last of them, without colors and pale shapes.
    [[nodiscard]] std::vector<QImage> ModelIn(const std::vector<std::size_t>& steps, PictureView from, bool andFinished = false);
    /// Asks where, and writes the instruction as a PDF file.
    void ExportAsPdf();
    /// Asks where, and writes the instruction for browsers.
    void Publish(bool asOneFile);
    /// Opens the window that shares the instruction on the network.
    void Share();
    /// Those before and after each unit, and which ones of the shop the instruction uses
    void SetChecklists(std::vector<core::Checklist> checklists, core::ShiftChecklists shifts);
    /// Gives the instruction a title for everyone who sees it. An empty one goes back to the name of the file. See NameOf.
    void SetTitle(const QString& title);
    /// Gives a part or an assembly another name. The steps keep it, because they know it by its ID.
    void RenamePart(const std::string& id, const QString& name);
    /// Marks these parts and assemblies as assembly fixtures, or makes them normal parts again. See docs/fixtures.md.
    void SetFixtures(const std::set<std::string>& ids, bool areFixtures);
    /// Shows these parts and assemblies in this way in the current step only. See docs/step_sight.md.
    void SetSight(const std::set<std::string>& ids, core::Sight sight);
    /// Colors and font of the instruction, wherever it is shown
    void SetLook(core::Look look);
    /// Gives what went wrong, or nothing.
    [[nodiscard]] QString ExportPdfTo(const QString& path, const PdfChoice& choice);
    /// Its title, or the name of its file when nobody chose a title. "Instruction" when it has neither
    [[nodiscard]] QString NameOfInstruction() const;
    [[nodiscard]] core::Result<publish::Published> PublishTo(const QString& path, bool asOneFile);
    /// Shows the user manual in a window of its own, at this topic or where it was.
    void OpenManual(const QString& topic = {});

    // For work that was not saved. These are in recovering.cpp, and docs/recovery.md describes them.
    /// Keeps a copy of changes that are not saved in this folder from now on. `pause` is how long a change waits for it, in
    /// milliseconds.
    void StartRecovery(const QString& folder, int pause = 10000);
    /// Asks about copies that a crash left there. Then opens the file `wanted`, if there is one and no copy was opened.
    void OfferRecovery(const QString& wanted = {});

    /// Undoes the last change in the field that has the focus, when it has changes of its own, or else in the instruction.
    void Undo();
    void Redo();

    /// Does what someone said. Gives what to tell them, which is often nothing.
    QString Obey(const voice::Command& command);

    // For AI programs. These are in assistant_panel.cpp.
    /// Lets AI programs on this computer use Author. Gives what went wrong, or nothing.
    QString StartAssistant();
    void StartAssistantIfWanted(); // When the user chose that for every start
    /// Changes the title or the steps so that TakeBackAssistant can undo it, and shows the step at the position that
    /// `change` gives. A change that fails must leave the project as it was.
    core::Result<std::size_t> ChangeSteps(const std::function<core::Result<std::size_t>(core::Project&)>& change);
    /// Undoes the last change when it is one of these. Gives why that is not possible, or nothing.
    QString TakeBackAssistant();
    /// Goes to a step and plays it.
    void ShowStep(std::size_t position);

signals:
    /// The reading has ended. `problem` is empty when the file is shown.
    void opened(const QString& problem);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void MakePanels();
    void MakeActions();
    void ChooseFile();
    void Finish(core::Result<core::Project> result); // Of the reading. In opening.cpp, like OpenFile and ShowWarnings
    /// Asks which model of the file is meant, and then calls `use` with its name in the file. In opening.cpp
    void AskWhichModel(const QString& path, const std::vector<core::ModelInFile>& models, std::function<void(const std::string& document)> use);
    // These are false when the project was not saved.
    bool Save();
    bool SaveAs();
    bool TrySave(const QString& path); // Says what went wrong
    /// Asks what to do with changes that are not saved. False when the user wants to stay.
    bool MayDiscard();
    void RememberFile(); // As it is on the disk now
    // These are in model_file.cpp, and also CheckModelFile and LinkModelTo.
    void MakeModelFileActions(QMenu& file);
    void ShowModelFile(); // After another project or another link
    void FinishCheck();
    void TellModelChanges(cad::ModelCheck& check);
    void TakeOver(core::Model now);
    void ChooseModelFile();
    void SavePicture();
    void SaveStepPicture();
    void SaveImage(const QImage& picture, const QString& name); // Asks where
    /// Shows whether there is something to save. Call it with `true` once after each change of the project, when all of it is
    /// done, because undo goes back from one call to the one before.
    void SetEdited(bool edited);
    void Display(core::Project project); // In place of the one before. Its file and the changes to undo stay
    /// Shows whether the file is read-only. That can change at any time, for example when a vault checks it out.
    void ShowFileState();
    [[nodiscard]] bool IsFileReadOnly() const;
    void SelectionChanged();
    void UpdateShownParts();
    void ShowWarnings();
    void EditChecklists(); // Of the instruction
    void EditShop();       // Checklists of a shift, gages and records
    void AddHelpMenu(); // In help_menu.cpp
    // These are in edit_menu.cpp, and also RenamePart.
    void AddEditMenu();
    void AskForPartName(); // Of the selected one
    [[nodiscard]] bool IsDrawnCable(const std::string& id) const;
    // These are in undoing.cpp, and also Undo and Redo.
    void AddUndoActions(QMenu& edit);
    void ShowUndoChoices(); // In the menu and the bar
    [[nodiscard]] bool HasOwnUndo(const QWidget* widget) const;
    void GoInHistory(bool back);
    void ShowOtherState(const core::Change& change, const core::Model& before);
    void ShowStepOrPhase(const core::Change& change); // Where the change was
    [[nodiscard]] std::size_t StepToShow(const core::Change& change) const;
    void ShowOtherModel();                            // With other parts from the model file
    void ShowChangedParts(const core::Model& before); // Names and cables
    // These are in instruction_title.cpp, and also SetTitle.
    QWidget* MakeTitleField(QWidget* steps); // Above the steps
    void ShowTitle();
    // These are in fixtures_menu.cpp, and also SetFixtures.
    void AddFixtureAction(QMenu& menu);
    void ShowFixtureChoice(); // Whether the selected parts are fixtures
    // These are in sight_menu.cpp, and also SetSight.
    void AddSightMenu(QMenu& menu);
    void ShowSightChoice(); // Of the selected parts in the current step, and of all in the tree
    // These are in look_menu.cpp.
    void AddLookActions(QMenu& menu);
    void EditLook();    // Of the instruction
    void EditAppLook(); // Of this app
    // These are false when the command is not for them.
    bool ObeyInSteps(const voice::Command& command);
    bool ObeyInView(voice::Action action);
    // These are in preview_menu.cpp.
    void MakePreviewAction();
    void ShowPreview(); // The current step, as operators will see it
    // These are in recovering.cpp.
    void KeepRecovery(); // After each change, and after saving
    void AskAboutCopies(std::vector<std::shared_ptr<KeptCopy>> copies, const QString& wanted); // One after the other
    void OpenCopy(const std::shared_ptr<KeptCopy>& copy, const QString& wanted);
    void ShowRecovered(const std::shared_ptr<KeptCopy>& copy); // The project in it is already open.
    // These are in step_movement.cpp.
    void ShowPartsOf(std::optional<std::size_t> step); // Without those that come later. All without a step
    void ShowToolsOf(std::optional<std::size_t> step); // On the screws that they fit
    void PlayStep(); // Shows how the parts of the step come to their places and change their shapes
    void ShowProgress(double progress); // From 0, where the step begins, to 1, where it is done
    // These are in flexible_panel.cpp.
    void ShowShapesBefore(); // Pale, of the parts that change their shape in the step
    void MakeFlexiblePanel(QDockWidget* beside);
    void ChooseFlexiblePart(); // The selected one, in the step that is shown
    void ShowChosenShape();    // The one that the author edits, with its points
    // These are in cable_panel.cpp.
    void MakeCablePanel(QDockWidget* beside);
    void ShowPartCount();
    void ShowCableList();   // In the tree and the steps, after cables were added, removed or renamed
    void ListCables();      // Without the steps
    void ShowChosenCable(); // The one that the author draws, with its points
    void MakeFeedbackPanel(QDockWidget* beside); // In feedback_panel.cpp
    // These are in assistant_panel.cpp.
    void MakeAssistant();
    [[nodiscard]] std::string WhyBusy() const; // For an AI program that wants to change something. Empty when it may
    void ShowChangedSteps(std::size_t position);

    static constexpr QLatin1StringView kWarningsName{"notEverythingShown"};
    static constexpr QLatin1StringView kModelFileName{"modelFile"};

    ModelTree* tree_ = nullptr;
    ViewWidget* view_ = nullptr;
    StepEditor* steps_ = nullptr;
    FlexiblePage* flexible_ = nullptr;
    CablePage* cables_ = nullptr;
    FeedbackPage* feedback_ = nullptr;
    int openNotes_ = 0;    // Of operators, about this instruction
    QString notesMessage_; // In the status bar about them, the last one
    QLabel* notShown_ = nullptr; // In the status bar: how many parts are missing in the model
    bool editsShapes_ = false; // The panel for flexible parts is in front.
    bool editsCables_ = false; // The panel for cables is in front.
    QSlider* explosion_ = nullptr;
    QAction* open_ = nullptr;
    QAction* save_ = nullptr;
    QAction* saveAs_ = nullptr;
    QAction* checkModel_ = nullptr;
    QAction* chooseModel_ = nullptr;
    QAction* picture_ = nullptr;
    QAction* stepPicture_ = nullptr;
    QAction* pdf_ = nullptr;
    QAction* publishFolder_ = nullptr;
    QAction* publishFile_ = nullptr;
    QAction* share_ = nullptr;
    QAction* checklists_ = nullptr;
    QAction* look_ = nullptr;
    QAction* hide_ = nullptr;
    QAction* fixture_ = nullptr;
    QMenu* sightMenu_ = nullptr; // How the current step shows the selected parts
    std::map<core::Sight, QAction*> sights_; // The choices in it
    QAction* rename_ = nullptr;
    QAction* undo_ = nullptr;
    QAction* redo_ = nullptr;
    QLineEdit* titleField_ = nullptr; // Empty while nobody has chosen a title
    QAction* play_ = nullptr;
    QAction* previewAction_ = nullptr;
    QAction* followSteps_ = nullptr; // Shows the model as it is in the current step
    VoiceBar* voiceBar_ = nullptr;
    ManualWindow* manual_ = nullptr; // Only after it was opened once
    Preview* preview_ = nullptr;     // The same
    Recovery* recovery_ = nullptr;   // Only after StartRecovery
    shared::VoiceControl voice_;
    QVariantAnimation arriving_;
    std::map<std::string, core::Vec3> sides_; // From where the parts of the step arrive
    std::optional<motion::ShapeChanges> changes_; // Of the flexible parts in the step that the view shows
    double progress_ = 1.0; // Of the movement in that step
    std::optional<core::Step> toolsOf_; // The step whose tools the view shows, as it was then
    core::Project project_;
    core::History history_; // Of the project
    QString file_;    // Of the project
    std::optional<core::FileState> fileState_; // As this window knows it
    std::string fileMark_; // Of its content, as core::MarkOf
    QLabel* modelChanged_ = nullptr; // In the status bar
    QFutureWatcher<std::shared_ptr<cad::ModelCheck>> checking_;
    int modelNumber_ = 0;   // Goes up with every other model or link
    int checkedNumber_ = 0; // The one that is being compared
    bool checkWasAsked_ = false;
    std::optional<core::FileState> modelFileState_; // Of the model file, when it was last looked at
    bool openingCopy_ = false; // As in OpenFile
    QString opening_; // The file that is being read
    std::shared_ptr<std::vector<core::ModelInFile>> choices_; // The models in it, when the user has to choose one
    std::optional<core::FileState> openingState_;
    std::set<std::string> hidden_; // Parts that the user hid
    QFutureWatcher<core::Result<core::Project>> reading_;
    std::function<void(const QString&)> tellOpened_; // Who waits for the end of the reading
    AssistantConnection* assistant_ = nullptr;
    AssistantDialog* assistantDialog_ = nullptr;
};

} // namespace instructor::desktop
