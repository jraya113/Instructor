#include "preview_mode.hpp"

#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace instructor::shared {

namespace {

QString& Folder() {
    static QString folder;
    return folder;
}

} // namespace

QByteArray LineOf(const PreviewRequest& request) {
    const QJsonObject all{{QStringLiteral("file"), request.file}, {QStringLiteral("step"), request.step}, {QStringLiteral("name"), request.name}};
    return QJsonDocument(all).toJson(QJsonDocument::Compact) + '\n';
}

std::optional<PreviewRequest> PreviewRequestFrom(const QByteArray& line) {
    const auto all = QJsonDocument::fromJson(line).object();
    const PreviewRequest request{all.value(QStringLiteral("file")).toString(), all.value(QStringLiteral("step")).toInt(),
                                 all.value(QStringLiteral("name")).toString()};
    if (request.file.isEmpty() || request.step < 1) {
        return std::nullopt;
    }
    return request;
}

QString PreviewSocketOf(const QString& folder) {
    return QFileInfo(folder).fileName() + QStringLiteral("-link"); // On Linux it is a file beside the folder.
}

void SetPreviewFolder(const QString& folder) { Folder() = folder; }

bool IsPreview() { return !Folder().isEmpty(); }

QString PreviewFolder() { return Folder(); }

} // namespace instructor::shared
