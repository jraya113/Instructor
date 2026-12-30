#include "player.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/core/project_file.hpp"

#include <QVariantMap>
#include <QtConcurrentRun>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace instructor::tablet {

namespace {

core::Result<core::Project> Read(const std::filesystem::path& file, bool isProject) {
    if (isProject) {
        return core::LoadProject(file);
    }
    auto model = cad::OpenModel(file);
    if (!model) {
        return core::Result<core::Project>::Failure(std::move(model.error));
    }
    core::Project project;
    project.title = model.value.name;
    project.model = std::move(model.value);
    project.steps = PlaceholderSteps(project.model);
    return core::Result<core::Project>::Success(std::move(project));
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

} // namespace

Player::Player(QObject* parent) : QObject(parent) {
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] {
        auto result = reading_.result();
        if (result) {
            ShowProject(std::move(result.value));
        } else {
            SetProblem(QString::fromStdString(result.error));
        }
        emit busyChanged();
    });
}

Player::~Player() {
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void Player::open(const QUrl& file) {
    if (IsBusy()) {
        return;
    }
    SetProblem({});
    const QString path = file.toLocalFile();
    const auto ending = QString::fromUtf8(core::kProjectEnding.data(), static_cast<qsizetype>(core::kProjectEnding.size()));
    const bool isProject = path.endsWith(ending, Qt::CaseInsensitive);
    reading_.setFuture(QtConcurrent::run([from = std::filesystem::path(path.toStdU16String()), isProject] { return Read(from, isProject); }));
    emit busyChanged();
}

void Player::next() {
    GoTo(position_ + 1);
}

void Player::previous() {
    if (position_ > 0) {
        GoTo(position_ - 1);
    }
}

void Player::GoTo(std::size_t position) {
    if (project_ && position < project_->steps.size() && position != position_) {
        position_ = position;
        emit stepChanged();
    }
}

void Player::ShowProject(core::Project project) {
    project_ = std::make_shared<const core::Project>(std::move(project));
    position_ = 0;
    SetProblem({});
    emit projectChanged();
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
    return project_ ? QString::fromStdString(project_->title) : QString();
}

int Player::Count() const {
    return project_ ? static_cast<int>(project_->steps.size()) : 0;
}

QString Player::StepTitle() const {
    const auto* step = Current();
    return step ? QString::fromStdString(step->title) : QString();
}

QString Player::Text() const {
    const auto* step = Current();
    return step ? QString::fromStdString(step->text) : QString();
}

QVariantList Player::Tools() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& tool : step->tools) {
            all << QVariantMap{{QStringLiteral("name"), QString::fromStdString(tool.name)},
                               {QStringLiteral("setting"), QString::fromStdString(tool.setting)},
                               {QStringLiteral("count"), tool.count}};
        }
    }
    return all;
}

QVariantList Player::Notes() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& note : step->notes) {
            all << QVariantMap{{QStringLiteral("kind"), NameOf(note.kind)}, {QStringLiteral("text"), QString::fromStdString(note.text)}};
        }
    }
    return all;
}

bool Player::HasWarning() const {
    const auto* step = Current();
    return step && std::any_of(step->notes.begin(), step->notes.end(), [](const auto& note) {
               return note.kind == core::NoteKind::Warning || note.kind == core::NoteKind::Caution;
           });
}

std::set<std::string> Player::MissingParts() const {
    return Current() ? project_->PartsStillMissing(position_) : std::set<std::string>();
}

std::set<std::string> Player::NewParts() const {
    const auto* step = Current();
    return step ? std::set<std::string>(step->parts.begin(), step->parts.end()) : std::set<std::string>();
}

} // namespace instructor::tablet
