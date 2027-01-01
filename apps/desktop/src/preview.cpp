#include "preview.hpp"

#include "instructor/core/project_file.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <filesystem>
#include <utility>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace instructor::desktop {

namespace {
constexpr int kPatience = 3000; // Milliseconds, for Operator to end by itself
} // namespace

QString Preview::OperatorBesideAuthor() {
#ifdef Q_OS_WIN
    const auto name = QStringLiteral("SparkAssemblerOperator.exe");
#else
    const auto name = QStringLiteral("SparkAssemblerOperator");
#endif
    return QDir(QCoreApplication::applicationDirPath()).filePath(name);
}

Preview::Preview(QString program, QObject* parent)
    : QObject(parent), program_(std::move(program)), folder_(QDir(QDir::tempPath()).filePath(QStringLiteral("instructor-preview-XXXXXX"))) {
    server_.setSocketOptions(QLocalServer::UserAccessOption); // Nobody else on this computer
    connect(&server_, &QLocalServer::newConnection, this, [this] {
        link_ = server_.nextPendingConnection();
        connect(link_, &QLocalSocket::disconnected, link_, &QObject::deleteLater);
        Send();
    });
    operator_.setProcessChannelMode(QProcess::ForwardedChannels);
    connect(&operator_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError problem) {
        if (problem == QProcess::FailedToStart) {
            emit failed(tr("Spark Assembler Operator, which shows the preview, does not start: %1").arg(operator_.errorString()));
        }
    });
    connect(&operator_, &QProcess::finished, this, [this](int, QProcess::ExitStatus status) {
        delete link_; // The next one brings its own.
        if (status == QProcess::CrashExit) {
            emit failed(tr("The preview has ended because of an error in Spark Assembler Operator. You can open it again."));
        }
        emit closed();
    });
}

Preview::~Preview() {
    server_.disconnect(this);
    operator_.disconnect(this);
    server_.close();
    delete link_; // Operator ends when it notices that.
    if (IsOpen() && !operator_.waitForFinished(kPatience)) {
        operator_.kill();
        operator_.waitForFinished(kPatience);
    }
}

QString Preview::Show(const core::Project& project, std::size_t step, const QString& name) {
    if (!QFileInfo::exists(program_)) {
        return tr("The preview needs Spark Assembler Operator, which is not in the folder of Author. Install Spark Assembler again.");
    }
    if (!folder_.isValid()) {
        return tr("There is no place for the file of the preview: %1").arg(folder_.errorString());
    }
    if (!server_.isListening() && !server_.listen(shared::PreviewSocketOf(folder_.path()))) {
        return tr("The preview cannot be reached: %1").arg(server_.errorString());
    }
    // A new name each time, because Operator may still read the last one.
    const auto file = QStringLiteral("preview-%1.winst").arg(++number_);
    const auto saved = core::SaveProject(project, std::filesystem::path(folder_.filePath(file).toStdU16String()));
    if (!saved) {
        return QString::fromStdString(saved.error);
    }
    if (!request_.file.isEmpty()) {
        QFile::remove(folder_.filePath(request_.file)); // Windows keeps it while Operator reads it. Then it goes with the folder.
    }
    request_ = {file, static_cast<int>(step) + 1, name};
    if (!IsOpen()) {
        operator_.start(program_, {QStringLiteral("--preview=") + folder_.path()});
    } else if (link_) {
        AllowToComeToTheFront();
        Send();
    } // Otherwise it is just starting, and gets this as soon as it is ready.
    return {};
}

void Preview::Send() {
    link_->write(shared::LineOf(request_));
    link_->flush();
}

void Preview::AllowToComeToTheFront() const {
#ifdef Q_OS_WIN
    AllowSetForegroundWindow(static_cast<DWORD>(operator_.processId())); // Windows lets only the program in front do that.
#endif
}

} // namespace instructor::desktop
