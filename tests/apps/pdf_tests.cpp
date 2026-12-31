#include "drawing_pages.hpp"
#include "main_window.hpp"
#include "pdf_dialog.hpp"
#include "pdf_export.hpp"
#include "step_sheet.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

#include <QComboBox>
#include <QSettings>
#include <QTextDocument>

#include <array>
#include <fstream>

namespace {

using instructor::core::Project;
using instructor::desktop::PdfDialog;
using instructor::desktop::PictureView;
using instructor::test::Box;
using instructor::test::TestFolder;

/// A battery with a check of its voltage, held by two clips, one of which another step adds
Project Battery() {
    Project project;
    project.title = "Assembly1";
    project.model.name = "Assembly1";
    project.model.roots = {{"", "Battery", Box(50, 30, 20), std::nullopt, {}},
                           {"", "Clip", Box(5, 5, 5, {0, 0, 20}), std::nullopt, {}},
                           {"", "Clip", Box(5, 5, 5, {20, 0, 20}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    auto& step = project.AddStep(0);
    step.title = "Battery";
    step.parts = {"Battery", "Clip", "Clip#2"};
    instructor::core::Question voltage;
    voltage.kind = instructor::core::AnswerKind::Measure;
    voltage.min = 7.4;
    voltage.max = 8.4;
    voltage.unit = "V";
    step.notes = {{instructor::core::NoteKind::Check, "Voltage of the battery", voltage}};
    return project;
}

TEST(Pdf, AStepHasTheLimitsOfItsChecksAndItsNewParts) {
    const auto project = Battery();
    QTextDocument text;
    instructor::desktop::WriteStepText(project, 0, text);
    const QString plain = text.toPlainText();
    EXPECT_TRUE(plain.contains(QStringLiteral("7.4 to 8.4 V"))) << qPrintable(plain);
    EXPECT_TRUE(plain.contains(QStringLiteral("New parts"))) << qPrintable(plain);
    EXPECT_TRUE(plain.contains(QStringLiteral("Battery\n2 x Clip"))) << qPrintable(plain);
}

TEST(Pdf, AStepSaysWhichPartsItHides) {
    auto project = Battery();
    project.steps[0].parts = {"Battery"};
    project.steps[0].hidden = {"Clip"};
    QTextDocument text;
    instructor::desktop::WriteStepText(project, 0, text);
    EXPECT_TRUE(text.toPlainText().contains(QStringLiteral("In place, but not shown in this step: Clip"))) << qPrintable(text.toPlainText());
}

TEST(Pdf, HasTheChosenPaperAndTheNameOfTheInstruction) {
    const TestFolder folder;
    const auto project = Battery();
    for (const auto& [paper, ratio] : {std::pair{QPageSize::A4, 297.0 / 210.0}, std::pair{QPageSize::Letter, 11.0 / 8.5}}) {
        const auto path = folder / "out.pdf";
        ASSERT_EQ(instructor::desktop::ExportPdf(project, {}, QString::fromStdU16String(path.u16string()), {QStringLiteral("Guide"), paper}), QString());
        std::ifstream file(path, std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(file), {});
        const instructor::shared::DrawingPages pages(bytes);
        ASSERT_EQ(pages.Count(), 2);
        for (const int page : {1, 2}) {
            const QImage sheet = pages.Render(page, 1000);
            EXPECT_NEAR(static_cast<double>(sheet.width()) / sheet.height(), ratio, 0.01);
        }
        EXPECT_NE(bytes.find(std::string("\0G\0u\0i\0d\0e", 10)), std::string::npos) << "The title of the file";
    }
}

TEST(Pdf, ShowsThePhases) {
    const TestFolder folder;
    auto project = Battery();
    project.AddStep(1).title = "Cover";
    const auto path = folder / "out.pdf";
    const auto sheets = [&] {
        EXPECT_EQ(instructor::desktop::ExportPdf(project, {}, QString::fromStdU16String(path.u16string()), {QStringLiteral("Guide"), QPageSize::A4}), QString());
        std::ifstream file(path, std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(file), {});
        const instructor::shared::DrawingPages pages(bytes);
        EXPECT_EQ(pages.Count(), 3);
        return std::array{pages.Render(1, 1000), pages.Render(2, 1000), pages.Render(3, 1000)};
    };
    const auto without = sheets();
    project.StartPhase(1, "Finish");
    const auto with = sheets();
    EXPECT_NE(with[0], without[0]) << "The list of the steps";
    EXPECT_EQ(with[1], without[1]) << "This step has no phase";
    EXPECT_NE(with[2], without[2]);
}

TEST(Pdf, TheWindowNamesTheInstructionAfterItsFile) {
    instructor::desktop::MainWindow window;
    auto project = Battery();
    window.ShowProject(project, {});
    EXPECT_EQ(window.NameOfInstruction(), QStringLiteral("Assembly1"));
    window.ShowProject(project, QStringLiteral("somewhere/Drone guide.winst"));
    EXPECT_EQ(window.NameOfInstruction(), QStringLiteral("Drone guide"));
    project.title = "Mount the battery";
    window.ShowProject(project, QStringLiteral("somewhere/Drone guide.winst"));
    EXPECT_EQ(window.NameOfInstruction(), QStringLiteral("Mount the battery"));
}

TEST(PdfDialog, RemembersThePaperButNotTheView) {
    QSettings().remove(QStringLiteral("pdfPaper"));
    EXPECT_EQ(PdfDialog::PaperOf(QLocale::UnitedStates), QPageSize::Letter);
    EXPECT_EQ(PdfDialog::PaperOf(QLocale::Germany), QPageSize::A4);
    for (const int index : {0, 1}) { // One of them is not the usual one of this computer.
        PdfDialog dialog(nullptr);
        EXPECT_EQ(dialog.Choice().view, PictureView::AsOpened);
        dialog.findChild<QComboBox*>(QStringLiteral("pdfPaper"))->setCurrentIndex(index);
        dialog.findChild<QComboBox*>(QStringLiteral("pdfView"))->setCurrentIndex(1);
        EXPECT_EQ(dialog.Choice().view, PictureView::AsShown);
        const auto paper = dialog.Choice().paper;
        EXPECT_EQ(paper, index == 0 ? QPageSize::A4 : QPageSize::Letter);
        dialog.accept();
        const PdfDialog next(nullptr);
        EXPECT_EQ(next.Choice().paper, paper);
        EXPECT_EQ(next.Choice().view, PictureView::AsOpened);
    }
    QSettings().remove(QStringLiteral("pdfPaper"));
}

} // namespace
