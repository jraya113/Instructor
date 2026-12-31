#include "checklist_runner.hpp"

#include "instructor/core/needed.hpp"
#include "preview_mode.hpp"
#include "shop_place.hpp"

#include <QDate>
#include <QDateTime>
#include <QSettings>
#include <QVariantMap>
#include <QtConcurrentRun>

#include <algorithm>
#include <utility>

namespace instructor::tablet {

namespace {

using core::AnswerKind;
using core::When;
using shared::DeviceFolder;
using shared::Now;
using shared::PathOf;

constexpr int kNotReached = -1;                // In place of the number of records that went to the shop
constexpr qint64 kFresh = 60 * 1000;           // Milliseconds
constexpr qint64 kLongestShift = 16 * 60 * 60; // Seconds. After that, someone forgot to end it.

QString NameOf(AnswerKind kind) {
    switch (kind) {
    case AnswerKind::Measure: return QStringLiteral("measure");
    case AnswerKind::Text: return QStringLiteral("text");
    case AnswerKind::Gage: return QStringLiteral("gage");
    case AnswerKind::Ok:
    case AnswerKind::Tools: break;
    }
    return QStringLiteral("ok");
}

QString NameOf(checklists::Verdict verdict) {
    switch (verdict) {
    case checklists::Verdict::Open: return QStringLiteral("open");
    case checklists::Verdict::Good: return QStringLiteral("good");
    case checklists::Verdict::Bad: return QStringLiteral("bad");
    case checklists::Verdict::Released: return QStringLiteral("released");
    }
    return {};
}

QString ShiftSettingOf(const QString& station) { return QStringLiteral("shiftStarted/station-") + station; }

/// Keeps the notes for the next shift from the records of this month and the last one.
void AddHandovers(const std::filesystem::path& records, std::map<std::string, checklists::Record>& latest) {
    const auto today = QDate::currentDate();
    for (const auto& month : {today, today.addMonths(-1)}) {
        for (const auto& record : checklists::ReadRecords(records / PathOf(month.toString(QStringLiteral("yyyy-MM")))).records) {
            auto& known = latest[record.circumstances.station];
            if (record.when == When::ShiftEnd && record.finished.utc > known.finished.utc) {
                known = record;
            }
        }
    }
}

} // namespace

ChecklistRunner::ChecklistRunner(QObject* parent) : QObject(parent), shopFolder_(shared::ShopFolder()) {
    connect(this, &ChecklistRunner::opened, this, &ChecklistRunner::answered);
    connect(this, &ChecklistRunner::answered, this, [this] { SetProblem(problemHere_, {}); }); // It counted what was open before.
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] {
        shop_ = reading_.result();
        sinceRead_.start();
        QStringList problems;
        for (const auto& problem : shop_.shop.problems) {
            problems << QString::fromStdString(problem);
        }
        SetProblem(problemReading_, problems.join(QLatin1Char('\n')));
        emit shopChanged();
        AskBeforeTheWork();
    });
    connect(&sending_, &QFutureWatcherBase::finished, this, [this] {
        const auto sent = sending_.result();
        SetProblem(problemSending_, QString::fromStdString(sent.error));
        areRecordsInShop_ = sent && sent.value != kNotReached && !sendAgain_;
        emit resultChanged();
        if (sendAgain_) {
            SendRecords();
        }
    });
    ReadShopFolder();
}

ChecklistRunner::~ChecklistRunner() {
    reading_.disconnect(this);
    sending_.disconnect(this);
    reading_.waitForFinished();
    sending_.waitForFinished();
}

void ChecklistRunner::SetPlayer(Player* player) {
    if (player_ == player) {
        return;
    }
    player_ = player;
    if (player) {
        connect(player, &Player::stepChanged, this, [this] {
            SetProblem(problemHere_, {});
            forgetResult();
        });
        connect(player, &Player::unitChanged, this, [this] {
            doneForUnit_.clear();
            unit_.clear();
            recordsOfUnit_ = 0;
        });
        // Another file, another place or the next unit
        connect(player, &Player::projectChanged, this, [this] {
            run_.reset();
            waiting_.clear();
            moment_ = Moment::None;
            emit opened();
            emit shopChanged(); // The shift belongs to the station.
            AskBeforeTheWork();
        });
    }
    emit playerChanged();
}

void ChecklistRunner::setShopFolder(const QUrl& folder) {
    WaitForShop();
    const QString path = folder.toLocalFile();
    shared::SetShopFolder(path);
    shopFolder_ = PathOf(path);
    shop_ = {};
    sinceRead_.invalidate();
    SetProblem(problemReading_, {});
    SetProblem(problemSending_, {});
    emit shopChanged();
    ReadShopFolder();
}

ChecklistRunner::FromShop ChecklistRunner::Read(const std::filesystem::path& shop, const std::filesystem::path& device) {
    FromShop read{checklists::ReadShop(shop, device / "shop"), {}};
    std::map<std::string, checklists::Record> latest;
    AddHandovers(checklists::RecordsIn(device), latest); // First, because records go from here to the shop meanwhile.
    AddHandovers(checklists::RecordsIn(shop), latest);
    for (const auto& [station, record] : latest) {
        read.handovers[station] = record.circumstances.handover;
    }
    return read;
}

void ChecklistRunner::ReadShopFolder() {
    if (HasShop() && !reading_.isRunning()) {
        reading_.setFuture(QtConcurrent::run([shop = shopFolder_, device = DeviceFolder()] { return Read(shop, device); }));
    }
    SendRecords();
}

void ChecklistRunner::SendRecords() {
    sendAgain_ = sending_.isRunning(); // It may have looked for records before the newest one was there.
    if (HasShop() && !sendAgain_) {
        sending_.setFuture(QtConcurrent::run([shop = shopFolder_, device = checklists::RecordsIn(DeviceFolder())] {
            std::error_code problem;
            // Without the network, the records wait on the device. The problem with the folder is shown already.
            return std::filesystem::is_directory(shop, problem) ? checklists::DeliverRecords(device, checklists::RecordsIn(shop)) : core::Result<int>::Success(int{kNotReached});
        }));
    }
}

void ChecklistRunner::WaitForShop() {
    reading_.waitForFinished();
    sending_.waitForFinished();
}

bool ChecklistRunner::ShiftRuns() const {
    const auto station = player_ ? player_->Station() : QString();
    const auto started = QSettings().value(ShiftSettingOf(station)).toLongLong();
    const auto age = QDateTime::currentSecsSinceEpoch() - started;
    return age >= 0 && age < kLongestShift;
}

std::vector<core::Checklist> ChecklistRunner::OfTheUnit(When when) const {
    std::vector<core::Checklist> found;
    const auto station = player_->Station().toStdString();
    for (const auto& checklist : player_->Project()->checklists) {
        const bool isHere = checklist.stations.empty() || station.empty() || std::ranges::find(checklist.stations, station) != checklist.stations.end();
        if (checklist.when == when && isHere && !doneForUnit_.contains(checklist.id)) {
            found.push_back(checklist);
        }
    }
    return found;
}

void ChecklistRunner::AskBeforeTheWork() {
    // While the shop folder is read, nobody knows yet what to ask. Its end calls this again.
    if (!player_ || !player_->HasProject() || player_->NeedsPlace() || IsOpen() || (HasShop() && reading_.isRunning())) {
        return;
    }
    if (HasShop() && !ShiftRuns() && player_->ShiftChecklists().atStart) {
        if (!sinceRead_.isValid() || sinceRead_.hasExpired(kFresh)) { // Gages and notes can have changed.
            ReadShopFolder();
            return;
        }
        Ask(Moment::ShiftStart, checklists::ChecklistsFor(shop_.shop, When::ShiftStart, player_->Station().toStdString()));
    } else {
        Ask(Moment::UnitStart, OfTheUnit(When::UnitStart));
    }
}

void ChecklistRunner::askForStep() {
    if (player_ && !IsOpen()) {
        Ask(Moment::Step, {player_->QuestionsOfTheStep()});
    }
}

void ChecklistRunner::finishUnit() {
    if (!player_ || IsOpen()) {
        return;
    }
    SetProblem(problemHere_, {});
    const auto open = player_->LeaveLastStep();
    const auto checklists = OfTheUnit(When::UnitEnd);
    if (!open.isEmpty() && !checklists.empty()) {
        SetProblem(problemHere_, tr("These steps are not finished yet: %1").arg(open.join(QStringLiteral(", "))));
        return;
    }
    Ask(Moment::UnitEnd, checklists);
}

void ChecklistRunner::endShift() {
    if (player_ && HasShop() && !IsOpen()) {
        // An instruction without this checklist ends the shift at once.
        Ask(Moment::ShiftEnd, player_->ShiftChecklists().atEnd ? checklists::ChecklistsFor(shop_.shop, When::ShiftEnd, player_->Station().toStdString())
                                                               : std::vector<core::Checklist>());
    }
}

checklists::Situation ChecklistRunner::SituationHere() const {
    checklists::Situation situation;
    if (!player_ || !player_->HasProject()) {
        return situation;
    }
    const auto addGage = [&situation](const core::Question& question) {
        if (!question.gage.empty() && std::ranges::find(situation.gages, question.gage) == situation.gages.end()) {
            situation.gages.push_back(question.gage);
        }
    };
    const auto steps = player_->StepsHere();
    situation.tools = core::NeededFor(steps).tools;
    for (const auto& step : steps) {
        for (const auto& note : step.notes) {
            if (note.kind == core::NoteKind::Check && note.question) {
                addGage(*note.question);
            }
        }
    }
    for (const auto when : {When::UnitStart, When::UnitEnd}) {
        for (const auto& checklist : OfTheUnit(when)) {
            std::ranges::for_each(checklist.questions, addGage);
        }
    }
    for (const auto& name : player_->OtherPlaces()) {
        situation.otherStations.push_back(name.toStdString());
    }
    return situation;
}

void ChecklistRunner::Ask(Moment moment, std::vector<core::Checklist> checklists) {
    moment_ = moment;
    waiting_.assign(std::make_move_iterator(checklists.begin()), std::make_move_iterator(checklists.end()));
    ShowNext();
}

void ChecklistRunner::ShowNext() {
    run_.reset();
    while (!waiting_.empty() && !run_) {
        auto prepared = checklists::Prepare(waiting_.front(), SituationHere());
        waiting_.pop_front();
        if (prepared.questions.empty()) {
            doneForUnit_.insert(prepared.id); // One without questions is how a shop says that it wants none.
            continue;
        }
        run_.emplace(std::move(prepared), shop_.shop.gages, Now().Today());
        if (const auto* number = UnitNumber(); number && !unit_.empty()) {
            run_->SetValue(number->id, unit_);
        }
    }
    if (run_) {
        emit opened();
    } else {
        AllAnswered();
    }
}

void ChecklistRunner::AllAnswered() {
    const auto moment = std::exchange(moment_, Moment::None);
    emit opened();
    const auto setting = ShiftSettingOf(player_ ? player_->Station() : QString());
    switch (moment) {
    case Moment::ShiftStart:
        QSettings().setValue(setting, QDateTime::currentSecsSinceEpoch());
        emit shopChanged();
        AskBeforeTheWork();
        break;
    case Moment::ShiftEnd:
        QSettings().remove(setting);
        emit shopChanged();
        sinceRead_.invalidate();
        AskBeforeTheWork(); // The next shift finds its checklist on the screen.
        break;
    case Moment::Step: player_->TickQuestions(); break;
    case Moment::UnitEnd:
        finishedUnit_ = FinishedUnit{unit_, recordsOfUnit_};
        player_->startNextUnit();
        finishedUnit_->isNew = false; // From now on, the next step takes the message away.
        emit resultChanged();
        break;
    case Moment::UnitStart:
    case Moment::None: break;
    }
}

bool ChecklistRunner::CanClose() const {
    const bool isOptional = moment_ == Moment::Step || moment_ == Moment::UnitEnd || moment_ == Moment::ShiftEnd;
    return isOptional || (IsOpen() && shared::IsPreview());
}

void ChecklistRunner::close() {
    if (CanClose()) {
        run_.reset();
        waiting_.clear();
        moment_ = Moment::None;
        SetProblem(problemHere_, {});
        emit opened();
    }
}

QString ChecklistRunner::Title() const { return run_ ? QString::fromStdString(run_->Checklist().title) : QString(); }

QString ChecklistRunner::Handover() const {
    if (moment_ != Moment::ShiftStart || !player_) {
        return {};
    }
    const auto found = shop_.handovers.find(player_->Station().toStdString());
    return found == shop_.handovers.end() ? QString() : QString::fromStdString(found->second);
}

QVariantList ChecklistRunner::Questions() const {
    QVariantList all;
    if (run_) {
        for (const auto& question : run_->Checklist().questions) {
            all << QVariantMap{{QStringLiteral("heading"), QString::fromStdString(question.heading)},
                               {QStringLiteral("text"), QString::fromStdString(question.text)},
                               {QStringLiteral("kind"), NameOf(question.kind)},
                               {QStringLiteral("unit"), QString::fromStdString(question.unit)},
                               {QStringLiteral("limits"), QString::fromStdString(checklists::LimitsOf(question))},
                               {QStringLiteral("stop"), question.stop}};
        }
    }
    return all;
}

QVariantList ChecklistRunner::Answers() const {
    QVariantList all;
    if (!run_) {
        return all;
    }
    const auto unfinished = run_->Unfinished();
    for (const auto& question : run_->Checklist().questions) {
        const auto found = run_->Answers().find(question.id);
        const auto answer = found == run_->Answers().end() ? checklists::Answer() : found->second;
        const auto judgement = run_->Judge(question);
        all << QVariantMap{{QStringLiteral("value"), QString::fromStdString(answer.value)},
                           {QStringLiteral("note"), QString::fromStdString(answer.note)},
                           {QStringLiteral("gage"), QString::fromStdString(run_->GageOf(question))},
                           {QStringLiteral("verdict"), NameOf(judgement.verdict)},
                           {QStringLiteral("why"), QString::fromStdString(judgement.why)},
                           {QStringLiteral("unfinished"), std::ranges::find(unfinished, question.id) != unfinished.end()}};
    }
    return all;
}

int ChecklistRunner::Left() const { return run_ ? static_cast<int>(run_->Unfinished().size()) : 0; }

const core::Question* ChecklistRunner::QuestionAt(int question) const {
    return run_ && question >= 0 && static_cast<std::size_t>(question) < run_->Checklist().questions.size()
               ? &run_->Checklist().questions[static_cast<std::size_t>(question)]
               : nullptr;
}

bool ChecklistRunner::UsesShifts() const {
    if (shared::IsPreview()) {
        return false; // They belong to the shop, not to the instruction.
    }
    const auto uses = player_ ? player_->ShiftChecklists() : core::ShiftChecklists{false, false};
    return uses.atStart || uses.atEnd;
}

const core::Question* ChecklistRunner::UnitNumber() const {
    if (!run_ || (moment_ != Moment::UnitStart && moment_ != Moment::UnitEnd)) {
        return nullptr;
    }
    const auto& questions = run_->Checklist().questions;
    const auto found = std::ranges::find(questions, AnswerKind::Text, &core::Question::kind);
    return found == questions.end() ? nullptr : &*found;
}

void ChecklistRunner::setValue(int question, const QString& value) {
    if (const auto* asked = QuestionAt(question)) {
        run_->SetValue(asked->id, value.toStdString());
        emit answered();
    }
}

void ChecklistRunner::setNote(int question, const QString& note) {
    if (const auto* asked = QuestionAt(question)) {
        run_->SetNote(asked->id, note.toStdString());
        emit answered();
    }
}

void ChecklistRunner::useGage(int question, const QString& gage) {
    if (const auto* asked = QuestionAt(question); asked && !gage.trimmed().isEmpty()) {
        run_->UseGage(asked->id, gage.trimmed().toStdString());
        emit answered();
    }
}

bool ChecklistRunner::release(int question, const QString& lead, const QString& reason) {
    const auto* asked = QuestionAt(question);
    if (!asked || !run_->Release(asked->id, lead.trimmed().toStdString(), reason.trimmed().toStdString())) {
        return false;
    }
    emit answered();
    return true;
}

void ChecklistRunner::okNext() {
    for (int i = 0; const auto* asked = QuestionAt(i); ++i) {
        const bool takesOk = asked->kind == AnswerKind::Ok || asked->kind == AnswerKind::Gage;
        if (takesOk && run_->Judge(*asked).verdict == checklists::Verdict::Open) {
            setValue(i, QString::fromLatin1(checklists::kOk.data(), static_cast<qsizetype>(checklists::kOk.size())));
            return;
        }
    }
}

bool ChecklistRunner::finish(const QString& name, const QString& handover) {
    if (!run_ || !player_) {
        return false;
    }
    if (const auto* number = UnitNumber(); number && run_->Answers().contains(number->id)) {
        unit_ = run_->Answers().at(number->id).value;
    }
    checklists::Circumstances about;
    about.name = name.trimmed().toStdString();
    about.station = player_->Station().toStdString();
    about.instruction = player_->Title().toStdString();
    about.unit = moment_ == Moment::ShiftStart || moment_ == Moment::ShiftEnd ? std::string() : unit_;
    about.handover = moment_ == Moment::ShiftEnd ? handover.trimmed().toStdString() : std::string();
    const auto record = checklists::Finish(*run_, std::move(about), Now());
    if (!record) {
        SetProblem(problemHere_, QString::fromStdString(record.error));
        return false;
    }
    // On the device first, so that a slow or missing network never holds up the work.
    if (const auto saved = checklists::SaveRecord(record.value, checklists::RecordsIn(DeviceFolder())); !saved) {
        SetProblem(problemHere_, QString::fromStdString(saved.error));
        return false;
    }
    name_ = name.trimmed();
    if (moment_ == Moment::UnitStart || moment_ == Moment::UnitEnd) {
        doneForUnit_.insert(run_->Checklist().id);
    }
    if (moment_ != Moment::ShiftStart && moment_ != Moment::ShiftEnd) {
        ++recordsOfUnit_;
    }
    areRecordsInShop_ = false;
    SetProblem(problemHere_, {});
    SendRecords();
    ShowNext();
    return true;
}

QString ChecklistRunner::Problem() const {
    QStringList all{problemHere_, problemReading_, problemSending_};
    all.removeAll(QString());
    return all.join(QLatin1Char('\n'));
}

void ChecklistRunner::SetProblem(QString& kept, const QString& problem) {
    if (kept != problem) {
        kept = problem;
        emit problemChanged();
    }
}

} // namespace instructor::tablet
