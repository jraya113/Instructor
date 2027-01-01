// The pictures that the main window makes of the model and of a step

#include "main_window.hpp"

#include "instructor/core/fixtures.hpp"
#include "instructor/core/instruction_name.hpp"
#include "instructor/core/step_sight.hpp"
#include "step_display.hpp"
#include "step_editor.hpp"
#include "step_sheet.hpp"
#include "view_widget.hpp"
#include "window_files.hpp"

#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>

#include <filesystem>

namespace instructor::desktop {

QString MainWindow::NameOfInstruction() const {
    const auto name = core::NameOf(project_, std::filesystem::path(file_.Path().toStdU16String()));
    return name.empty() ? tr("Instruction") : QString::fromStdString(name);
}

QImage MainWindow::StepPicture() {
    const auto step = steps_->CurrentStep();
    if (!step) {
        return {};
    }
    return MakeStepSheet(project_, *step, ModelIn({*step}, PictureView::AsShown).front(), NameOfInstruction());
}

std::vector<QImage> MainWindow::ModelIn(const std::vector<std::size_t>& steps, PictureView from, bool andFinished) {
    display_->Finish();
    auto& view = view_->View();
    const auto camera = view.CameraNow();
    const double explosion = view.Explosion();
    auto& hiddenByAuthor = display_->HiddenByAuthor();
    const auto hidden = hiddenByAuthor;
    if (from == PictureView::AsOpened) {
        hiddenByAuthor.clear();
        view.SetExplosion(0.0);
        view.SetPale({});
        display_->Show(std::nullopt); // All of it decides how far away the camera is.
        view.LookFromFront();
    }
    std::vector<QImage> pictures;
    for (const auto step : steps) {
        display_->Show(step);
        display_->ShowShapesBefore();
        auto busy = core::PartsAddedBy(project_.model, project_.steps.at(step));
        busy.merge(display_->Moving());
        view.Select(busy);
        pictures.push_back(view_->Picture());
    }
    view.SetPale({});
    view.Select({});
    if (andFinished) {
        if (!steps.empty()) { // The last step can hide parts, but the finished product has all of them.
            for (const auto& part : core::SightIn(project_, steps.back()).hidden) {
                view.SetHidden(part, hiddenByAuthor.contains(part));
            }
        }
        view.SetSeeThrough({});
        pictures.push_back(view_->Picture());
    }
    hiddenByAuthor = hidden; // Back to what the user looked at
    view.SetExplosion(explosion);
    view.SetCamera(camera);
    SelectionChanged();
    UpdateShownParts();
    return pictures;
}

void MainWindow::SavePicture() {
    SaveImage(view_->Picture(), NameOfInstruction());
}

void MainWindow::SaveStepPicture() {
    if (const auto step = steps_->CurrentStep()) {
        SaveImage(StepPicture(), QStringLiteral("%1 %2").arg(*step + 1).arg(QString::fromStdString(project_.steps[*step].title)));
    }
}

void MainWindow::SaveImage(const QImage& picture, const QString& name) {
    const QSettings settings;
    const QString suggested =
        settings.value(kFolderSetting).toString() + QLatin1Char('/') + FileName(name) + QStringLiteral(".png");
    const QString path = QFileDialog::getSaveFileName(this, tr("Save picture"), suggested, tr("PNG picture (*.png);;JPEG picture (*.jpg *.jpeg)"));
    if (!path.isEmpty() && !picture.save(path)) {
        QMessageBox::warning(this, tr("Not saved"), tr("The picture cannot be saved there."));
    }
}

} // namespace instructor::desktop
