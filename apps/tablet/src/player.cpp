#include "player.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/checklists/run.hpp"
#include "instructor/core/fixtures.hpp"
#include "instructor/core/instruction_name.hpp"
#include "instructor/core/step_sight.hpp"
#include "drawing_pages.hpp"
#include "media_images.hpp"

#include <QQmlEngine>
#include <QVariantMap>
#include <QtConcurrentRun>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace instructor::tablet {

namespace {

core::Result<core::Project> Read(const std::filesystem::path& file) {
    auto project = cad::OpenProject(file);
    if (project && project.value.steps.empty()) {
        project.value.steps = PlaceholderSteps(project.value.model);
    }
    return project;
}
QString NameOf(core::NoteKind kind) {
    switch (kind) {
    case core::NoteKind::Info: return QStringLiteral("info");
    case core::NoteKind::Caution: return QStringLiteral("caution");
    case core::NoteKind::Warning: return QStringLiteral("warning");
    case core::NoteKind::Check: return QStringLiteral("check");
    }
    return {};
}


bool AsksForMore(const core::Note& note) { return note.kind == core::NoteKind::Check && note.question.has_value(); }

} // namespace

Player::Player(QObject* parent) : QObject(parent) {
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] {
        auto result = reading_.result();
        if (result) {
            const auto name = opening_.isEmpty() ? QString::fromStdString(core::NameOf(result.value, file_)) : opening_;
            ShowProject(std::move(result.value), name);
        } else {
            SetProblem(QString::fromStdString(result.error));
        }
        emit busyChanged();
    });
    connect(this, &Player::stepChanged, this, &Player::checksChanged);
    connect(&clip_, &shared::ClipPlayer::playingChanged, this, &Player::clipChanged);
    connect(&clip_, &shared::ClipPlayer::failed, this, [this](const QString& problem) {
        clipProblem_ = problem;
        emit clipChanged();
    });
}

Player::~Player() {
    clip_.disconnect(this);
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void Player::open(const QUrl& file, const QString& name) {
    if (IsBusy()) {
        return;
    }
    SetProblem({});
    const QString path = file.toLocalFile();
    opening_ = name;
    file_ = path.toStdU16String();
    reading_.setFuture(QtConcurrent::run([from = std::filesystem::path(path.toStdU16String())] { return Read(from); }));
    emit busyChanged();
}

void Player::next() {
    if (Step() < Count()) {
        goTo(Step() + 1);
    }
}

void Player::previous() {
    if (Step() > 1) {
        goTo(Step() - 1);
    }
}

void Player::goTo(int step) {
    if (step >= 0 && step <= Count() && Count() > 0) {
        GoTo(own_[static_cast<std::size_t>((step == 0 ? Count() : step) - 1)]);
    }
}

void Player::choosePlace(const QString& station, const QString& place) {
    if (!project_) {
        return;
    }
    stopClip();
    station_ = station.toStdString();
    place_ = place.toStdString();
    hasPlace_ = true;
    own_ = project_->StepsAt(station_, place_);
    if (std::ranges::find(own_, position_) == own_.end()) {
        position_ = own_.empty() ? project_->steps.size() : own_.front();
    }
    emit projectChanged();
    emit stepChanged();
}

void Player::changePlace() {
    hasPlace_ = false;
    emit projectChanged();
}

void Player::confirmFinished() {
    if (Current()) {
        const auto before = project_->StepsBefore(position_);
        doneSteps_.insert(before.begin(), before.end());
        emit stepChanged();
    }
}

void Player::GoTo(std::size_t position) {
    if (project_ && position < project_->steps.size() && position != position_) {
        stopClip();
        if (position > position_ && OpenChecks() == 0 && WaitsFor().isEmpty()) {
            doneSteps_.insert(position_);
        }
        position_ = position;
        emit stepChanged();
    }
}

void Player::ShowProject(core::Project project, const QString& name) {
    stopClip();
    name_ = name.isEmpty() ? QString::fromStdString(project.title) : name;
    project_ = std::make_shared<const core::Project>(std::move(project));
    position_ = 0;
    own_ = project_->StepsAt({}, {});
    station_.clear();
    place_.clear();
    hasPlace_ = false;
    doneChecks_.clear();
    doneSteps_.clear();
    pages_.clear();
    ++projectNumber_;
    if (auto* engine = qmlEngine(this); engine && !images_) {
        images_ = new MediaImages();
        engine->addImageProvider(QString::fromLatin1(MediaImages::kName), images_);
    }
    if (images_) {
        images_->SetProject(project_);
    }
    SetProblem({});
    emit unitChanged();
    emit projectChanged();
    emit stepChanged();
}

void Player::StartAt(int step) {
    if (NeedsPlace()) {
        choosePlace({}, {});
    }
    if (step <= 1 || step > Count()) {
        return; // It is at the first step already.
    }
    position_ = own_[static_cast<std::size_t>(step - 1)];
    for (std::size_t i = 0; i < position_; ++i) {
        doneSteps_.insert(i);
    }
    emit stepChanged();
}

void Player::SetProblem(const QString& problem) {
    if (problem_ != problem) {
        problem_ = problem;
        emit problemChanged();
    }
}

const core::Step* Player::Current() const {
    return project_ && position_ < project_->steps.size() ? &project_->steps[position_] : nullptr;
}

QString Player::Title() const {
    return project_ ? name_ : QString();
}

QStringList Player::Fixtures() const {
    QStringList names;
    if (project_) {
        for (const auto& name : core::FixtureNames(project_->model)) {
            names << QString::fromStdString(name);
        }
    }
    return names;
}

int Player::Count() const {
    return static_cast<int>(own_.size());
}

int Player::Step() const {
    const auto found = std::ranges::find(own_, position_);
    return found == own_.end() ? 0 : static_cast<int>(found - own_.begin()) + 1;
}

QVariantList Player::Places() const {
    QVariantList all;
    const auto add = [&all](const std::string& station, const std::string& place, const QString& name) {
        all << QVariantMap{{QStringLiteral("station"), QString::fromStdString(station)}, {QStringLiteral("place"), QString::fromStdString(place)}, {QStringLiteral("name"), name}};
    };
    if (!project_ || project_->stations.empty()) {
        return all;
    }
    for (const auto& station : project_->stations) {
        const auto name = QString::fromStdString(station.name);
        for (const auto& place : station.places) {
            add(station.id, place.id, tr("%1, %2").arg(name, QString::fromStdString(place.name)));
        }
        add(station.id, {}, station.places.empty() ? name : tr("%1, all places").arg(name));
    }
    add({}, {}, tr("All steps"));
    return all;
}

QString Player::PlaceName() const {
    for (const auto& each : Places()) {
        const auto place = each.toMap();
        if (hasPlace_ && place.value(QStringLiteral("station")).toString().toStdString() == station_ && place.value(QStringLiteral("place")).toString().toStdString() == place_) {
            return place.value(QStringLiteral("name")).toString();
        }
    }
    return {};
}

QStringList Player::WaitsFor() const {
    QStringList all;
    if (!Current()) {
        return all;
    }
    for (const auto position : project_->StepsBefore(position_)) {
        if (!doneSteps_.contains(position)) {
            const auto& step = project_->steps[position];
            const auto where = project_->WhereOf(step);
            const auto title = QString::fromStdString(step.title);
            all << (where.empty() ? title : tr("%1 (%2)").arg(title, QString::fromStdString(where)));
        }
    }
    return all;
}

QString Player::StepTitle() const {
    const auto* step = Current();
    return step ? QString::fromStdString(step->title) : QString();
}

QString Player::Text() const {
    const auto* step = Current();
    return step ? QString::fromStdString(step->text) : QString();
}

QString Player::HiddenParts() const {
    return Current() ? QString::fromStdString(core::HiddenText(*project_, position_)) : QString();
}

QVariantList Player::Fasteners() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& each : step->fasteners) {
            all << QVariantMap{{QStringLiteral("name"), QString::fromStdString(each.name)},
                               {QStringLiteral("size"), QString::fromStdString(each.size)},
                               {QStringLiteral("torque"), QString::fromStdString(each.torque)},
                               {QStringLiteral("count"), each.count}};
        }
    }
    return all;
}

QVariantList Player::Tools() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& tool : step->tools) {
            all << QVariantMap{{QStringLiteral("name"), QString::fromStdString(tool.name)},
                               {QStringLiteral("setting"), QString::fromStdString(tool.setting)},
                               {QStringLiteral("count"), tool.count},
                               {QStringLiteral("picture"), SourceOf(tool.picture)}};
        }
    }
    return all;
}

QVariantList Player::Notes() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& note : step->notes) {
            all << QVariantMap{{QStringLiteral("kind"), NameOf(note.kind)}, {QStringLiteral("text"), QString::fromStdString(note.text)},
                               {QStringLiteral("limits"), note.question ? QString::fromStdString(checklists::LimitsOf(*note.question)) : QString()},
                               {QStringLiteral("asks"), AsksForMore(note)}};
        }
    }
    return all;
}

QString Player::SourceOf(const std::string& media) const {
    if (!project_ || !project_->media.contains(media)) {
        return {};
    }
    const auto name = QString::fromUtf8(QUrl::toPercentEncoding(QString::fromStdString(media)));
    return QStringLiteral("image://%1/%2/%3").arg(QLatin1String(MediaImages::kName)).arg(projectNumber_).arg(name);
}

QVariantList Player::Pictures() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& each : step->attachments) {
            if (each.kind == core::MediaKind::Picture && project_->media.contains(each.media)) {
                all << QVariantMap{{QStringLiteral("source"), SourceOf(each.media)}, {QStringLiteral("caption"), QString::fromStdString(each.caption)}};
            }
        }
    }
    return all;
}

QVariantList Player::Drawings() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& each : step->attachments) {
            const auto file = project_->media.find(each.media);
            if (each.kind != core::MediaKind::Drawing || file == project_->media.end()) {
                continue;
            }
            auto known = pages_.find(each.media);
            if (known == pages_.end()) {
                known = pages_.emplace(each.media, shared::DrawingPages(file->second).Count()).first;
            }
            if (known->second > 0) {
                all << QVariantMap{{QStringLiteral("source"), SourceOf(each.media) + QLatin1Char('/')},
                                   {QStringLiteral("caption"), QString::fromStdString(each.caption)},
                                   {QStringLiteral("page"), std::clamp(each.page, 1, known->second)},
                                   {QStringLiteral("pages"), known->second}};
            }
        }
    }
    return all;
}

QVariantList Player::Clips() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& each : step->attachments) {
            const bool isVideo = each.kind == core::MediaKind::Video;
            if ((isVideo || each.kind == core::MediaKind::Audio) && project_->media.contains(each.media)) {
                all << QVariantMap{{QStringLiteral("isVideo"), isVideo},
                                   {QStringLiteral("name"), QString::fromStdString(each.media)},
                                   {QStringLiteral("caption"), QString::fromStdString(each.caption)}};
            }
        }
    }
    return all;
}

void Player::playClip(const QString& name, QObject* screen) {
    stopClip();
    const auto media = name.toStdString();
    if (!project_ || !project_->media.contains(media)) {
        return;
    }
    const auto& bytes = project_->media.at(media);
    clipName_ = name;
    clip_.Play(QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size())), name, screen);
}

void Player::stopClip() {
    clip_.Stop();
    if (!clipProblem_.isEmpty()) {
        clipProblem_.clear();
        emit clipChanged();
    }
}

bool Player::HasWarning() const {
    const auto* step = Current();
    return step && std::any_of(step->notes.begin(), step->notes.end(), [](const auto& note) {
               return note.kind == core::NoteKind::Warning || note.kind == core::NoteKind::Caution;
           });
}

void Player::toggleCheck(int note) {
    const auto* step = Current();
    if (!step || note < 0 || static_cast<std::size_t>(note) >= step->notes.size() || step->notes[static_cast<std::size_t>(note)].kind != core::NoteKind::Check ||
        AsksForMore(step->notes[static_cast<std::size_t>(note)])) {
        return;
    }
    auto& done = doneChecks_[step->id];
    if (done.erase(note) == 0) {
        done.insert(note);
    }
    emit checksChanged();
}

void Player::tickNextCheck() {
    const auto* step = Current();
    const auto done = DoneChecks();
    for (int i = 0; step && i < static_cast<int>(step->notes.size()); ++i) {
        const auto& note = step->notes[static_cast<std::size_t>(i)];
        if (note.kind == core::NoteKind::Check && !AsksForMore(note) && !done.contains(i)) {
            toggleCheck(i);
            return;
        }
    }
}

core::Checklist Player::QuestionsOfTheStep() const {
    core::Checklist questions;
    if (const auto* step = Current()) {
        questions.id = step->id;
        questions.title = step->title;
        questions.when = core::When::Step;
        for (const auto& note : step->notes) {
            if (AsksForMore(note)) {
                questions.questions.push_back(*note.question);
                questions.questions.back().text = note.text;
            }
        }
    }
    return questions;
}

void Player::TickQuestions() {
    const auto* step = Current();
    for (std::size_t i = 0; step && i < step->notes.size(); ++i) {
        if (AsksForMore(step->notes[i])) {
            doneChecks_[step->id].insert(static_cast<int>(i));
        }
    }
    emit checksChanged();
}

QStringList Player::LeaveLastStep() {
    if (Current() && OpenChecks() == 0 && WaitsFor().isEmpty()) {
        doneSteps_.insert(position_);
        emit stepChanged();
    }
    QStringList open;
    for (const auto position : own_) {
        if (!doneSteps_.contains(position)) {
            open << QString::fromStdString(project_->steps[position].title);
        }
    }
    return open;
}

void Player::startNextUnit() {
    if (!project_) {
        return;
    }
    stopClip();
    doneChecks_.clear();
    doneSteps_.clear();
    position_ = own_.empty() ? project_->steps.size() : own_.front();
    emit unitChanged();
    emit projectChanged();
    emit stepChanged();
}

std::vector<core::Step> Player::StepsHere() const {
    std::vector<core::Step> here;
    for (const auto position : own_) {
        here.push_back(project_->steps[position]);
    }
    return here;
}

QStringList Player::OtherPlaces() const {
    QStringList names;
    for (std::size_t i = 0; project_ && i < project_->steps.size(); ++i) {
        const auto name = QString::fromStdString(project_->WhereOf(project_->steps[i]));
        if (std::ranges::find(own_, i) == own_.end() && !name.isEmpty() && !names.contains(name)) {
            names << name;
        }
    }
    return names;
}

QStringList Player::StepTitles() const {
    QStringList titles;
    for (const auto position : own_) {
        titles << QString::fromStdString(project_->steps[position].title);
    }
    return titles;
}

QStringList Player::PhaseStarts() const {
    QStringList names;
    for (const auto position : own_) {
        names << QString::fromStdString(project_->PhaseStartingAt(own_, position));
    }
    return names;
}

QString Player::Phase() const {
    const auto* step = Current();
    const auto* phase = step ? project_->PhaseOf(*step) : nullptr;
    return phase ? QString::fromStdString(phase->name) : QString();
}

QList<int> Player::DoneSteps() const {
    QList<int> done;
    for (std::size_t i = 0; i < own_.size(); ++i) {
        if (doneSteps_.contains(own_[i])) {
            done << static_cast<int>(i) + 1;
        }
    }
    return done;
}

QList<int> Player::DoneChecks() const {
    const auto* step = Current();
    const auto done = step ? doneChecks_.find(step->id) : doneChecks_.end();
    return done == doneChecks_.end() ? QList<int>() : QList<int>(done->second.begin(), done->second.end());
}

int Player::OpenChecks() const {
    const auto* step = Current();
    const auto all = step ? std::count_if(step->notes.begin(), step->notes.end(), [](const auto& note) { return note.kind == core::NoteKind::Check; }) : 0;
    return static_cast<int>(all) - static_cast<int>(DoneChecks().size());
}

std::set<std::string> Player::MissingParts() const {
    return Current() ? project_->PartsStillMissing(position_) : std::set<std::string>();
}

std::set<std::string> Player::NewParts() const {
    const auto* step = Current();
    return step ? core::PartsAddedBy(project_->model, *step) : std::set<std::string>();
}

} // namespace instructor::tablet
