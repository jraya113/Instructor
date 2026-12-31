#pragma once

#include "instructor/checklists/calendar.hpp"
#include "instructor/checklists/records.hpp"
#include "instructor/checklists/run.hpp"
#include "instructor/checklists/shop.hpp"
#include "player.hpp"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace instructor::tablet {

/// Shows the checklists at their moments, one after the other, and keeps a record of each. See docs/checklists.md.
class ChecklistRunner : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(instructor::tablet::Player* player READ GetPlayer WRITE SetPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool open READ IsOpen NOTIFY opened)
    Q_PROPERTY(bool canClose READ CanClose NOTIFY opened)
    Q_PROPERTY(bool endsShift READ EndsShift NOTIFY opened)
    Q_PROPERTY(QString title READ Title NOTIFY opened)
    Q_PROPERTY(QString handover READ Handover NOTIFY opened)
    Q_PROPERTY(QVariantList questions READ Questions NOTIFY opened)
    Q_PROPERTY(QVariantList answers READ Answers NOTIFY answered)
    Q_PROPERTY(int left READ Left NOTIFY answered)
    Q_PROPERTY(QString operatorName READ OperatorName NOTIFY answered)
    Q_PROPERTY(QString problem READ Problem NOTIFY problemChanged)
    Q_PROPERTY(bool hasShop READ HasShop NOTIFY shopChanged)
    Q_PROPERTY(bool usesShifts READ UsesShifts NOTIFY shopChanged)
    Q_PROPERTY(bool shiftRuns READ ShiftRuns NOTIFY shopChanged)

public:
    explicit ChecklistRunner(QObject* parent = nullptr);
    ~ChecklistRunner() override;

    /// The folder that the devices of the shop share. An empty one ends the use of checklists for shifts.
    Q_INVOKABLE void setShopFolder(const QUrl& folder);
    /// The questions of the step that need more than a tick
    Q_INVOKABLE void askForStep();
    /// The checklists after the last step. Without any, the next unit begins at once.
    Q_INVOKABLE void finishUnit();
    Q_INVOKABLE void endShift();

    Q_INVOKABLE void setValue(int question, const QString& value);
    Q_INVOKABLE void setNote(int question, const QString& note);
    Q_INVOKABLE void useGage(int question, const QString& gage);
    Q_INVOKABLE bool release(int question, const QString& lead, const QString& reason);
    /// Answers the first open question that takes OK. For the voice.
    Q_INVOKABLE void okNext();
    /// Saves the record, and shows the next checklist. Tells if it did.
    Q_INVOKABLE bool finish(const QString& name, const QString& handover);
    /// Only for one that nobody has to fill in now
    Q_INVOKABLE void close();

    [[nodiscard]] Player* GetPlayer() const { return player_; }
    void SetPlayer(Player* player);
    [[nodiscard]] bool IsOpen() const { return run_.has_value(); }
    [[nodiscard]] bool CanClose() const;
    [[nodiscard]] bool EndsShift() const { return moment_ == Moment::ShiftEnd; }
    [[nodiscard]] QString Title() const;
    [[nodiscard]] QString Handover() const;       // The note of the last shift, at the start of this one
    [[nodiscard]] QVariantList Questions() const; // Each with heading, text, kind, unit, limits and stop
    [[nodiscard]] QVariantList Answers() const;   // For each question value, note, verdict, why, gage, and unfinished
    [[nodiscard]] int Left() const;
    [[nodiscard]] QString OperatorName() const { return name_; }
    [[nodiscard]] QString Problem() const;
    [[nodiscard]] bool HasShop() const { return !shopFolder_.empty(); }
    [[nodiscard]] bool UsesShifts() const; // False when the instruction leaves out both checklists
    [[nodiscard]] bool ShiftRuns() const;

    /// Waits until the shop folder is read and the records are sent.
    void WaitForShop();

signals:
    void playerChanged();
    void opened(); // Or closed
    void answered();
    void problemChanged();
    void shopChanged();

private:
    enum class Moment { None, ShiftStart, UnitStart, Step, UnitEnd, ShiftEnd };

    /// What a second thread reads, because the network can be slow
    struct FromShop {
        checklists::Shop shop;
        std::map<std::string, std::string> handovers; // The last note for the next shift, by the ID of the station
    };
    [[nodiscard]] static FromShop Read(const std::filesystem::path& shop, const std::filesystem::path& device);

    void ReadShopFolder();
    void SendRecords();
    /// Shows what has to be answered before the work goes on.
    void AskBeforeTheWork();
    void Ask(Moment moment, std::vector<core::Checklist> checklists);
    void ShowNext();
    void AllAnswered();
    [[nodiscard]] checklists::Situation SituationHere() const;
    [[nodiscard]] std::vector<core::Checklist> OfTheUnit(core::When when) const;
    [[nodiscard]] const core::Question* QuestionAt(int question) const;
    [[nodiscard]] const core::Question* UnitNumber() const; // The question for it. Null when this checklist has none
    void SetProblem(QString& kept, const QString& problem);

    QPointer<Player> player_;
    std::filesystem::path shopFolder_;
    FromShop shop_;
    QElapsedTimer sinceRead_; // Of the shop folder
    std::optional<checklists::Run> run_;
    std::deque<core::Checklist> waiting_; // The ones after this
    Moment moment_ = Moment::None;
    std::set<std::string> doneForUnit_; // The IDs of the checklists that are finished for this unit
    std::string unit_;                  // Its serial number
    QString name_;                      // Of the operator, as typed last
    QString problemHere_;    // Why this checklist or unit is not finished
    QString problemReading_; // From the shop folder
    QString problemSending_; // Records to it
    QFutureWatcher<FromShop> reading_;
    QFutureWatcher<core::Result<int>> sending_;
    bool sendAgain_ = false; // A record was finished meanwhile
};

} // namespace instructor::tablet
