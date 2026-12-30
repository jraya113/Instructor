#pragma once

#include "instructor/core/model.hpp"
#include "instructor/core/result.hpp"

#include <QFutureWatcher>
#include <QMainWindow>

class QAction;
class QSlider;

namespace instructor::desktop {

class ModelTree;
class ViewWidget;

/// The window of the desktop app.
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    /// Reads the file in the background, and then shows it or says why that is not possible.
    void OpenFile(const QString& path);
    void ShowModel(core::Model model);

    [[nodiscard]] const core::Model& Model() const { return model_; }

signals:
    /// The reading has ended. `problem` is empty when the model is shown.
    void opened(const QString& problem);

private:
    void MakeActions();
    void ChooseFile();
    void Finish(core::Result<core::Model> result);
    void SelectionChanged();

    ModelTree* tree_ = nullptr;
    ViewWidget* view_ = nullptr;
    QSlider* explosion_ = nullptr;
    QAction* open_ = nullptr;
    QAction* hide_ = nullptr;
    core::Model model_;
    QFutureWatcher<core::Result<core::Model>> reading_;
};

} // namespace instructor::desktop
