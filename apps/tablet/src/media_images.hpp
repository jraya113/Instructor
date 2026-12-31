#pragma once

#include "instructor/core/project.hpp"

#include <QMutex>
#include <QQuickImageProvider>

#include <memory>

namespace instructor::tablet {

/// Gives the screens the pictures of a project, as "image://media/<number of the project>/<name>", and the pages of its
/// drawings with "/<page>" behind that.
/// The number keeps Qt from showing a picture of another project that has the same name.
class MediaImages final : public QQuickImageProvider {
public:
    static constexpr auto kName = "media";

    MediaImages() : QQuickImageProvider(QQuickImageProvider::Image) {}
    void SetProject(std::shared_ptr<const core::Project> project);
    /// Qt calls this from other threads too.
    QImage requestImage(const QString& id, QSize* size, const QSize& wanted) override;

private:
    QMutex mutex_;
    std::shared_ptr<const core::Project> project_;
};

} // namespace instructor::tablet
