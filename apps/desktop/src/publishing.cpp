// How the window gives an instruction to paper and to browsers

#include "main_window.hpp"

#include "browser_notes.hpp"
#include "drawing_pages.hpp"
#include "feedback_page.hpp"
#include "pdf_export.hpp"
#include "share_dialog.hpp"
#include "shop_place.hpp"
#include "window_files.hpp"

#include <QBuffer>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QStatusBar>

#include <algorithm>
#include <filesystem>
#include <numeric>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr auto kPublishSetting = "lastPublishedFolder";
constexpr int kMostPages = 30;    // Of one drawing. Of a longer one, browsers get the pages that a step begins with.
constexpr int kPagePixels = 2400; // Of the longer side

std::string PngOf(const QImage& picture) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    picture.save(&buffer, "PNG");
    return bytes.toStdString();
}

publish::DrawingPictures DrawingsOf(const core::Project& project) {
    publish::DrawingPictures all;
    for (const auto& step : project.steps) {
        for (const auto& each : step.attachments) {
            const auto file = project.media.find(each.media);
            if (each.kind != core::MediaKind::Drawing || file == project.media.end()) {
                continue;
            }
            const shared::DrawingPages pages(file->second);
            auto& pictures = all[each.media];
            const bool isLong = pages.Count() > kMostPages;
            const int first = isLong ? std::clamp(each.page, 1, pages.Count()) : 1;
            const int last = isLong ? first : pages.Count();
            for (int page = first; page <= last; ++page) {
                if (!pictures.contains(page)) {
                    pictures[page] = PngOf(pages.Render(page, kPagePixels));
                }
            }
        }
    }
    return all;
}

} // namespace

QString FileName(QString text) {
    static const QRegularExpression kNotInFileNames(QStringLiteral("[\\\\/:*?\"<>|]"));
    return text.replace(kNotInFileNames, QStringLiteral("_"));
}

void MainWindow::ExportAsPdf() {
    PdfDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    QSettings settings;
    const QString last = settings.value(kPublishSetting, settings.value(kFolderSetting)).toString();
    const QString name = FileName(NameOfInstruction());
    const QString path =
        QFileDialog::getSaveFileName(this, tr("Export as PDF"), last + QLatin1Char('/') + name + QStringLiteral(".pdf"), tr("PDF file (*.pdf)"));
    if (path.isEmpty()) {
        return;
    }
    settings.setValue(kPublishSetting, QFileInfo(path).absolutePath());
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const QString problem = ExportPdfTo(path, dialog.Choice());
    QGuiApplication::restoreOverrideCursor();
    if (problem.isEmpty()) {
        statusBar()->showMessage(tr("Exported %1").arg(QFileInfo(path).fileName()));
    } else {
        QMessageBox::warning(this, tr("Not exported"), problem);
    }
}

QString MainWindow::ExportPdfTo(const QString& path, const PdfChoice& choice) {
    std::vector<std::size_t> steps(project_.steps.size());
    std::iota(steps.begin(), steps.end(), std::size_t{0});
    return ExportPdf(project_, ModelIn(steps, choice.view, true), path, {NameOfInstruction(), choice.paper});
}

void MainWindow::Publish(bool asOneFile) {
    QSettings settings;
    const QString last = settings.value(kPublishSetting, settings.value(kFolderSetting)).toString();
    const QString name = FileName(NameOfInstruction());
    QString path;
    if (asOneFile) {
        path = QFileDialog::getSaveFileName(this, tr("Publish as one file"), last + QLatin1Char('/') + name + QStringLiteral(".html"), tr("Web page (*.html)"));
    } else {
        path = QFileDialog::getExistingDirectory(this, tr("Where to put the folder \"%1\"").arg(name), last);
        path += path.isEmpty() ? QString() : QLatin1Char('/') + name;
    }
    if (path.isEmpty()) {
        return;
    }
    settings.setValue(kPublishSetting, QFileInfo(path).absolutePath());

    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const auto done = PublishTo(path, asOneFile);
    QGuiApplication::restoreOverrideCursor();
    if (!done) {
        QMessageBox::warning(this, tr("Not published"), QString::fromStdString(done.error).toHtmlEscaped());
        return;
    }
    statusBar()->showMessage(tr("Published %1").arg(QFileInfo(path).fileName()));
    QStringList remarks;
    if (done.value.isSimplified) {
        remarks << tr("The model is large, so browsers get it with less detail.");
    }
    if (const auto clips = publish::ClipsForFewBrowsers(project_); !clips.empty()) {
        QStringList names;
        for (const auto& clip : clips) {
            names << QString::fromStdString(clip).toHtmlEscaped();
        }
        remarks << tr("Many browsers cannot play these clips: %1. MP4 works nearly everywhere.").arg(names.join(QStringLiteral(", ")));
    }
    for (const auto& each : project_.steps) {
        for (const auto& drawing : each.attachments) {
            const auto file = project_.media.find(drawing.media);
            const QString media = QString::fromStdString(drawing.media).toHtmlEscaped();
            if (drawing.kind == core::MediaKind::Drawing && file != project_.media.end() && shared::DrawingPages(file->second).Count() > kMostPages) {
                const QString remark = tr("%1 has more than %2 pages. Browsers get only those that a step begins with.").arg(media).arg(kMostPages);
                if (!remarks.contains(remark)) {
                    remarks << remark;
                }
            }
        }
    }
    if (!remarks.isEmpty()) {
        QMessageBox::information(this, tr("Published"), remarks.join(QStringLiteral("<br><br>")));
    }
}

void MainWindow::Share() {
    auto* dialog = findChild<ShareDialog*>();
    if (!dialog) {
        dialog = new ShareDialog(
            [this](const QString& folder) {
                const auto done = PublishTo(folder, false);
                return done ? QString() : QString::fromStdString(done.error);
            },
            [this] {
                const auto shop = shared::ShopFolder();
                return shop.empty() ? share::NoteKeeper() : KeeperOf(project_, feedback::FeedbackIn(shop));
            },
            PrivateNetworks(), this);
        connect(dialog, &ShareDialog::noteArrived, feedback_, &FeedbackPage::Refresh);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    dialog->show(); // The user can go on working beside it.
    dialog->raise();
    dialog->activateWindow();
}

core::Result<publish::Published> MainWindow::PublishTo(const QString& path, bool asOneFile) {
    std::vector<std::size_t> steps(project_.steps.size());
    std::iota(steps.begin(), steps.end(), std::size_t{0});
    publish::Pictures pictures;
    for (const auto& picture : ModelIn(steps, PictureView::AsOpened)) {
        pictures.views.push_back(PngOf(picture));
    }
    pictures.drawings = DrawingsOf(project_);
    pictures.name = NameOfInstruction().toStdString();
    const auto read = [](const char* name) {
        QFile file(QStringLiteral(":/browser/") + QLatin1String(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
    };
    const publish::ViewerFiles viewer{read("index.html"), read("viewer.css"), read("viewer.js")};
    const std::filesystem::path to(path.toStdU16String());
    return asOneFile ? publish::PublishFile(project_, pictures, viewer, to) : publish::PublishFolder(project_, pictures, viewer, to);
}

} // namespace instructor::desktop
