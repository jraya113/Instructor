#include "player.hpp"

#include "instructor/cad/open_model.hpp"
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

void Player::open(const QUrl& file) {
    if (IsBusy()) {
        return;
    }
    SetProblem({});
    const QString path = file.toLocalFile();
    reading_.setFuture(QtConcurrent::run([from = std::filesystem::path(path.toStdU16String())] { return Read(from); }));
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
        stopClip();
        position_ = position;
        emit stepChanged();
    }
}

void Player::ShowProject(core::Project project) {
    stopClip();
    project_ = std::make_shared<const core::Project>(std::move(project));
    position_ = 0;
    ++projectNumber_;
    if (auto* engine = qmlEngine(this); engine && !images_) {
        images_ = new MediaImages();
        engine->addImageProvider(QString::fromLatin1(MediaImages::kName), images_);
    }
    if (images_) {
        images_->SetProject(project_);
    }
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

QVariantList Player::Pictures() const {
    QVariantList all;
    if (const auto* step = Current()) {
        for (const auto& each : step->attachments) {
            if (each.kind == core::MediaKind::Picture && project_->media.contains(each.media)) {
                const auto name = QString::fromUtf8(QUrl::toPercentEncoding(QString::fromStdString(each.media)));
                const auto source = QStringLiteral("image://%1/%2/%3").arg(QLatin1String(MediaImages::kName)).arg(projectNumber_).arg(name);
                all << QVariantMap{{QStringLiteral("source"), source}, {QStringLiteral("caption"), QString::fromStdString(each.caption)}};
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

std::set<std::string> Player::MissingParts() const {
    return Current() ? project_->PartsStillMissing(position_) : std::set<std::string>();
}

std::set<std::string> Player::NewParts() const {
    const auto* step = Current();
    return step ? std::set<std::string>(step->parts.begin(), step->parts.end()) : std::set<std::string>();
}

} // namespace instructor::tablet
