#pragma once

#include "clip_player.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <QFutureWatcher>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace instructor::tablet {

class MediaImages;

/// Goes through the steps of a work instruction. The screens show its properties and call its functions.
class Player : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool busy READ IsBusy NOTIFY busyChanged)
    Q_PROPERTY(bool hasProject READ HasProject NOTIFY projectChanged)
    Q_PROPERTY(QString title READ Title NOTIFY projectChanged)
    Q_PROPERTY(QString notShown READ NotShown NOTIFY projectChanged)
    Q_PROPERTY(QStringList fixtures READ Fixtures NOTIFY projectChanged)
    Q_PROPERTY(QString problem READ Problem NOTIFY problemChanged)
    Q_PROPERTY(int count READ Count NOTIFY projectChanged)
    Q_PROPERTY(QVariantList places READ Places NOTIFY projectChanged)
    Q_PROPERTY(QString placeName READ PlaceName NOTIFY projectChanged)
    Q_PROPERTY(bool needsPlace READ NeedsPlace NOTIFY projectChanged)
    Q_PROPERTY(QStringList waitsFor READ WaitsFor NOTIFY stepChanged)
    Q_PROPERTY(int step READ Step NOTIFY stepChanged)
    Q_PROPERTY(QStringList stepTitles READ StepTitles NOTIFY projectChanged)
    Q_PROPERTY(QStringList phaseStarts READ PhaseStarts NOTIFY projectChanged)
    Q_PROPERTY(QString phase READ Phase NOTIFY stepChanged)
    Q_PROPERTY(QList<int> doneSteps READ DoneSteps NOTIFY stepChanged)
    Q_PROPERTY(QString stepTitle READ StepTitle NOTIFY stepChanged)
    Q_PROPERTY(QString text READ Text NOTIFY stepChanged)
    Q_PROPERTY(QString hiddenParts READ HiddenParts NOTIFY stepChanged)
    Q_PROPERTY(QVariantList fasteners READ Fasteners NOTIFY stepChanged)
    Q_PROPERTY(QVariantList tools READ Tools NOTIFY stepChanged)
    Q_PROPERTY(QVariantList notes READ Notes NOTIFY stepChanged)
    Q_PROPERTY(QVariantList pictures READ Pictures NOTIFY stepChanged)
    Q_PROPERTY(QVariantList drawings READ Drawings NOTIFY stepChanged)
    Q_PROPERTY(QVariantList clips READ Clips NOTIFY stepChanged)
    Q_PROPERTY(QString playingClip READ PlayingClip NOTIFY clipChanged)
    Q_PROPERTY(QString clipProblem READ ClipProblem NOTIFY clipChanged)
    Q_PROPERTY(bool hasWarning READ HasWarning NOTIFY stepChanged)
    Q_PROPERTY(QList<int> doneChecks READ DoneChecks NOTIFY checksChanged)
    Q_PROPERTY(int openChecks READ OpenChecks NOTIFY checksChanged)

public:
    explicit Player(QObject* parent = nullptr);
    ~Player() override;

    /// Reads a project in the background. A model without steps gets one for each part.
    Q_INVOKABLE void open(const QUrl& file, const QString& name = {}); // Without a name, title and file say it.
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    /// Goes to this step, counted from 1. 0 stands for the last one.
    Q_INVOKABLE void goTo(int step);

    /// Plays a video clip or sound of the project, by its name. screen is the VideoOutput for a video.
    Q_INVOKABLE void playClip(const QString& name, QObject* screen = nullptr);
    Q_INVOKABLE void stopClip();

    /// Ticks a check of this step, or takes the tick away. `note` is its place in the notes.
    Q_INVOKABLE void toggleCheck(int note);
    /// Ticks the first check that has no tick yet.
    Q_INVOKABLE void tickNextCheck();

    /// Takes back all ticks and goes to the first step.
    Q_INVOKABLE void startNextUnit();

    /// Shows only the steps that someone at this place does. The IDs are from `places`.
    Q_INVOKABLE void choosePlace(const QString& station, const QString& place);
    /// Asks for the place again.
    Q_INVOKABLE void changePlace();
    /// The operator has seen that what this step waits for is finished.
    Q_INVOKABLE void confirmFinished();

    /// `name` is for the instruction, as core::NameOf gives it. Its title when this is empty
    void ShowProject(core::Project project, const QString& name = {});
    /// Goes to this step of all, counted from 1, as if everything before it was done. For a preview.
    void StartAt(int step);
    /// The checks of this step that need more than a tick, as one checklist
    [[nodiscard]] core::Checklist QuestionsOfTheStep() const;
    /// Ticks those, once they are answered.
    void TickQuestions();
    /// The last step counts as done when its checks are. Gives the titles of the steps here that are not done.
    QStringList LeaveLastStep();
    [[nodiscard]] std::vector<core::Step> StepsHere() const;
    [[nodiscard]] QStringList OtherPlaces() const; // Such as "Station 1, Left side", when they have steps of their own
    [[nodiscard]] QString Station() const { return QString::fromStdString(station_); } // The ID. Empty for all

    [[nodiscard]] bool IsBusy() const { return reading_.isRunning(); }
    [[nodiscard]] bool HasProject() const { return project_ != nullptr; }
    [[nodiscard]] core::ShiftChecklists ShiftChecklists() const { return project_ ? project_->shiftChecklists : core::ShiftChecklists{false, false}; }
    [[nodiscard]] QString Title() const;
    /// Which parts the model does not show. Empty when it shows all
    [[nodiscard]] QString NotShown() const { return project_ ? QString::fromStdString(core::NotShownText(project_->model)) : QString(); }
    [[nodiscard]] QStringList Fixtures() const; // The names of those that hold the product
    [[nodiscard]] QString Problem() const { return problem_; }
    [[nodiscard]] int Count() const; // Of the steps for this place. All others here count these too
    [[nodiscard]] int Step() const;  // From 1, or 0 without steps
    [[nodiscard]] QVariantList Places() const; // Each with station, place and name. Empty when the work is not divided
    [[nodiscard]] QString PlaceName() const;
    [[nodiscard]] bool NeedsPlace() const { return project_ && !project_->stations.empty() && !hasPlace_; }
    [[nodiscard]] QStringList WaitsFor() const; // Steps of others that have to be finished before this one
    [[nodiscard]] QStringList StepTitles() const; // Of all steps
    [[nodiscard]] QStringList PhaseStarts() const; // For each of these, the name of the phase that begins there. Mostly empty
    [[nodiscard]] QString Phase() const;           // That this step is in. Empty without one
    [[nodiscard]] QList<int> DoneSteps() const;   // Counted from 1. See doneSteps_
    [[nodiscard]] QString StepTitle() const;
    [[nodiscard]] QString Text() const;
    [[nodiscard]] QString HiddenParts() const; // Says which parts are in place, but not shown in this step. Often empty
    [[nodiscard]] QVariantList Fasteners() const; // Each with name, size, torque and count
    [[nodiscard]] QVariantList Tools() const; // Each with name, setting, count, and the source of its picture
    [[nodiscard]] QVariantList Notes() const; // Each with kind, text, limits, and asks: whether it needs more than a tick
    [[nodiscard]] QVariantList Pictures() const; // Each with source and caption
    [[nodiscard]] QVariantList Drawings() const; // Each with source, to which a page is added, caption, page and pages
    [[nodiscard]] QVariantList Clips() const;    // Videos and sounds, each with isVideo, name and caption
    [[nodiscard]] QString PlayingClip() const { return clip_.IsPlaying() ? clipName_ : QString(); }
    [[nodiscard]] QString ClipProblem() const { return clipProblem_; }
    [[nodiscard]] bool HasWarning() const;    // Or a caution
    [[nodiscard]] QList<int> DoneChecks() const; // The places of the ticked checks in the notes of this step
    [[nodiscard]] int OpenChecks() const;        // How many checks of this step have no tick yet

    /// Null without a project. It stays as it is while someone holds it.
    [[nodiscard]] std::shared_ptr<const core::Project> Project() const { return project_; }
    [[nodiscard]] std::size_t Position() const { return position_; } // From 0
    [[nodiscard]] std::set<std::string> MissingParts() const;
    [[nodiscard]] std::set<std::string> NewParts() const; // All that the step adds, without assemblies

signals:
    void busyChanged();
    void projectChanged();
    void stepChanged();
    void problemChanged();
    void clipChanged();
    void checksChanged();
    void unitChanged(); // The work begins anew, before stepChanged or projectChanged

private:
    [[nodiscard]] const core::Step* Current() const;
    void GoTo(std::size_t position);
    void SetProblem(const QString& problem);
    [[nodiscard]] QString SourceOf(const std::string& media) const; // For an Image. Empty when there is no such file

    std::shared_ptr<const core::Project> project_;
    std::size_t position_ = 0; // Among all steps of the project
    std::vector<std::size_t> own_; // The positions of the steps for this place
    std::string station_;
    std::string place_;
    bool hasPlace_ = false;
    mutable std::map<std::string, int> pages_; // How many each drawing has, because counting them takes time
    std::map<std::string, std::set<int>> doneChecks_; // By the ID of the step. Only until the project is closed
    std::set<std::size_t> doneSteps_; // Those that the operator left to go on with all checks ticked, and those of others that they saw finished
    QString name_;                  // Of the instruction
    QString opening_;               // The name of the one that is being read, if it is known before
    std::filesystem::path file_;    // Of the one that was opened last
    int projectNumber_ = 0;         // Counts the projects that were opened
    MediaImages* images_ = nullptr; // Belongs to the QML engine. Null without one, as in tests
    QString problem_;
    shared::ClipPlayer clip_;
    QString clipName_;
    QString clipProblem_;
    QFutureWatcher<core::Result<core::Project>> reading_;
};

} // namespace instructor::tablet
