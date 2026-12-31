#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

// Author previews an instruction in the real Operator. See docs/preview.md.
namespace instructor::shared {

/// What Author wants the preview to show. Goes through a local socket, one line each.
struct PreviewRequest {
    QString file; // Of the project, in the folder of the preview
    int step = 1; // Counted from 1, among all steps
    QString name{}; // Of the instruction, because that of the file says nothing here

    friend bool operator==(const PreviewRequest&, const PreviewRequest&) = default;
};
[[nodiscard]] QByteArray LineOf(const PreviewRequest& request);
/// Nothing when the line is none.
[[nodiscard]] std::optional<PreviewRequest> PreviewRequestFrom(const QByteArray& line);

/// The name of the socket, on which Author listens
[[nodiscard]] QString PreviewSocketOf(const QString& folder);

/// From now on, this program is only a preview. It knows no shop folder, and all that it writes goes to this folder,
/// which Author removes. An empty folder ends that, for tests.
void SetPreviewFolder(const QString& folder);
[[nodiscard]] bool IsPreview();
[[nodiscard]] QString PreviewFolder();

} // namespace instructor::shared
