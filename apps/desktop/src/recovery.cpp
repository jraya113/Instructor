#include "recovery.hpp"

#include "instructor/core/project_file.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>
#include <QtConcurrentRun>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace instructor::desktop {

namespace {

const auto kInfoFile = QStringLiteral("copy.json"); // Without it, a folder has no whole copy.
const auto kLockFile = QStringLiteral("lock");

// Saving a large instruction keeps the disk busy, so it waits this many times as long as the last copy took.
constexpr int kRest = 10;
constexpr int kLongestPause = 120000; // Milliseconds

std::filesystem::path PathFrom(const QString& path) {
    return path.toStdU16String();
}

QJsonObject ToJson(const CopyInfo& info, int number) {
    QJsonObject j{{QStringLiteral("number"), number},
                  {QStringLiteral("name"), info.name},
                  {QStringLiteral("original"), info.original},
                  {QStringLiteral("mark"), QString::fromStdString(info.mark)},
                  {QStringLiteral("time"), info.time.toString(Qt::ISODate)}};
    if (info.source) {
        j[QStringLiteral("source")] = QJsonObject{{QStringLiteral("file"), QString::fromStdU16String(info.source->file.u16string())},
                                                  {QStringLiteral("sha256"), QString::fromStdString(info.source->sha256)},
                                                  {QStringLiteral("document"), QString::fromStdString(info.source->document)}};
    }
    return j;
}

CopyInfo InfoFrom(const QJsonObject& j) {
    CopyInfo info{j[QStringLiteral("name")].toString(), j[QStringLiteral("original")].toString(), j[QStringLiteral("mark")].toString().toStdString()};
    info.time = QDateTime::fromString(j[QStringLiteral("time")].toString(), Qt::ISODate);
    if (const auto source = j[QStringLiteral("source")].toObject(); !source.isEmpty()) {
        info.source = core::ModelSource{PathFrom(source[QStringLiteral("file")].toString()), source[QStringLiteral("sha256")].toString().toStdString(),
                                        source[QStringLiteral("document")].toString().toStdString()};
    }
    return info;
}

QString NameOf(int number) {
    return QStringLiteral("copy-%1.winst").arg(number);
}

} // namespace

KeptCopy::KeptCopy(const QString& folder) : folder_(folder), lock_(std::make_unique<QLockFile>(QDir(folder).filePath(kLockFile))) {
    lock_->setStaleLockTime(0); // Author can be open for days. Only a program that is gone gives up its copy.
}

std::unique_ptr<KeptCopy> KeptCopy::Make(const QString& place, QString& problem) {
    const auto folder = QDir(place).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    std::unique_ptr<KeptCopy> copy;
    if (QDir().mkpath(folder)) {
        // Nobody else may read what is in there. On Windows, the folder of the user sees to that.
        QFile::setPermissions(place, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        copy.reset(new KeptCopy(folder));
    }
    if (!copy || !copy->lock_->tryLock()) {
        problem = Recovery::tr("The folder %1 cannot be written.").arg(QDir::toNativeSeparators(place));
        return nullptr;
    }
    return copy;
}

std::vector<std::shared_ptr<KeptCopy>> KeptCopy::LeftIn(const QString& place) {
    std::vector<std::shared_ptr<KeptCopy>> copies;
    for (const auto& folder : QDir(place).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const std::shared_ptr<KeptCopy> copy(new KeptCopy(folder.filePath()));
        if (!copy->lock_->tryLock()) {
            continue; // Another Author is at work there.
        }
        if (copy->Read()) {
            copies.push_back(copy);
        } else if (!QFile::exists(QDir(folder.filePath()).filePath(kInfoFile))) {
            copy->Remove(); // The crash came before the first copy was whole, or while it was being removed.
        }
    }
    std::ranges::sort(copies, std::ranges::greater(), [](const auto& copy) { return copy->info_.time; });
    return copies;
}

bool KeptCopy::Read() {
    QFile file(QDir(folder_).filePath(kInfoFile));
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const auto j = QJsonDocument::fromJson(file.readAll()).object();
    number_ = j[QStringLiteral("number")].toInt();
    info_ = InfoFrom(j);
    return number_ > 0 && QFile::exists(File());
}

QString KeptCopy::File() const {
    return number_ > 0 ? QDir(folder_).filePath(NameOf(number_)) : QString();
}

QString KeptCopy::NextFile() const {
    return QDir(folder_).filePath(NameOf(number_ + 1));
}

QString KeptCopy::Keep(CopyInfo info) {
    // The small file names the project file, and is replaced at once. So a crash at any moment leaves a whole copy.
    QSaveFile file(QDir(folder_).filePath(kInfoFile));
    const auto text = QJsonDocument(ToJson(info, number_ + 1)).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit()) {
        return file.errorString();
    }
    const QString last = File();
    ++number_;
    info_ = std::move(info);
    if (!last.isEmpty()) {
        QFile::remove(last);
    }
    return {};
}

void KeptCopy::Invalidate() {
    QFile::remove(QDir(folder_).filePath(kInfoFile));
}

void KeptCopy::Remove() {
    Invalidate(); // First, in case the program ends before the rest is gone
    lock_->unlock(); // Windows keeps the folder while the lock is open.
    QDir(folder_).removeRecursively();
}

Recovery::Recovery(QString place, int pause, std::function<Now()> now, QObject* parent)
    : QObject(parent), place_(std::move(place)), pause_(pause), now_(std::move(now)) {
    timer_.setSingleShot(true);
    timer_.setInterval(pause_);
    connect(&timer_, &QTimer::timeout, this, &Recovery::Write);
    connect(&writing_, &QFutureWatcherBase::finished, this, &Recovery::Finish);
}

Recovery::~Recovery() {
    writing_.disconnect(this);
    if (writing_.isRunning()) {
        writing_.waitForFinished();
        if (!isWanted_) {
            copy_->Remove();
        }
    }
}

void Recovery::Changed() {
    if (!timer_.isActive()) { // Not put off by more changes, so that someone who types without a pause also gets copies.
        timer_.start();
    }
}

void Recovery::Forget() {
    timer_.stop();
    copier_ = {}; // Its shapes take up memory.
    if (writing_.isRunning()) {
        isWanted_ = false; // Finish removes the copy.
        copy_->Invalidate();
    } else if (copy_) {
        copy_->Remove();
        copy_.reset();
    }
    Tell({});
}

void Recovery::Adopt(std::shared_ptr<KeptCopy> copy) {
    Forget();
    copy_ = std::move(copy);
}

void Recovery::Write() {
    if (writing_.isRunning()) {
        timer_.start();
        return;
    }
    took_.start();
    auto now = now_();
    auto project = copier_.Copy(*now.project);
    QString problem = QString::fromStdString(project.error);
    if (project && !copy_) {
        copy_ = KeptCopy::Make(place_, problem);
    }
    if (!project || !copy_) {
        Tell(problem);
        timer_.start(); // Maybe there is room later.
        return;
    }
    isWanted_ = true;
    writtenInfo_ = std::move(now.info);
    writtenInfo_.time = QDateTime::currentDateTime();
    writing_.setFuture(QtConcurrent::run([project = std::move(project.value), file = PathFrom(copy_->NextFile())] { return core::SaveProject(project, file); }));
}

void Recovery::Finish() {
    if (!isWanted_) {
        copy_->Remove();
        copy_.reset();
        return;
    }
    const auto saved = writing_.result();
    const QString problem = saved ? copy_->Keep(std::move(writtenInfo_)) : QString::fromStdString(saved.error);
    timer_.setInterval(static_cast<int>(std::clamp<qint64>(took_.elapsed() * kRest, pause_, std::max(pause_, kLongestPause))));
    Tell(problem);
    if (!problem.isEmpty()) {
        Changed();
    }
}

void Recovery::Tell(const QString& problem) {
    if (std::exchange(problem_, problem) != problem) {
        emit problemChanged(problem);
    }
}

} // namespace instructor::desktop
