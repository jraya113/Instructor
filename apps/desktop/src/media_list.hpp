#pragma once

#include "instructor/core/project.hpp"

#include <QImage>
#include <QWidget>

#include <functional>
#include <utility>

class QListWidget;
class QPushButton;

namespace instructor::desktop {

/// The pictures of a step. A caption is changed by clicking it.
class MediaList final : public QWidget {
    Q_OBJECT

public:
    explicit MediaList(QWidget* parent = nullptr);

    /// Shows this step of the project, or nothing for null. Call it again after steps were added or moved.
    void Show(core::Project* project, core::Step* step);
    /// Where "Picture of the view" gets its picture.
    void SetPictureSource(std::function<QImage()> source) { source_ = std::move(source); }
    /// Gives what went wrong, or nothing.
    QString AddFile(const QString& path);

signals:
    void edited();

private:
    void Add(const QString& name, const QByteArray& bytes, const QString& caption);
    void ChooseFiles();
    void TakeFromView();
    void ExportCurrent();
    void RemoveCurrent();
    void Fill();
    void UpdateButtons();
    [[nodiscard]] core::Attachment* Current();

    core::Project* project_ = nullptr;
    core::Step* step_ = nullptr;
    std::function<QImage()> source_;
    QListWidget* list_ = nullptr;
    QPushButton* export_ = nullptr;
    QPushButton* remove_ = nullptr;
};

} // namespace instructor::desktop
