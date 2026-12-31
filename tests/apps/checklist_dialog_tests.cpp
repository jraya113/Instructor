// The editors for checklists, gages and records in Author. The main function is in desktop_tests.cpp.

#include "checklist_dialog.hpp"
#include "checklist_editor.hpp"
#include "gage_table.hpp"
#include "instructor/checklists/standard.hpp"
#include "question_dialog.hpp"
#include "records_page.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <gtest/gtest.h>

namespace {

using namespace instructor;
using namespace instructor::desktop;
using core::AnswerKind;
using core::Question;
using core::When;
using namespace std::chrono_literals;

template <typename Widget>
Widget& Find(QWidget& window, const char* name) {
    auto* found = window.findChild<Widget*>(QString::fromLatin1(name));
    EXPECT_NE(found, nullptr) << name;
    return *found;
}

void Type(QWidget& window, const char* name, const char* text) {
    Find<QLineEdit>(window, name).setText(QString::fromUtf8(text));
}

void Choose(QuestionDialog& dialog, AnswerKind kind) {
    auto& kinds = Find<QComboBox>(dialog, "questionKind");
    kinds.setCurrentIndex(kinds.findData(static_cast<int>(kind)));
}

TEST(Questions, NeedLimitsThatMakeSense) {
    QuestionDialog dialog(Question(), nullptr);
    dialog.accept();
    EXPECT_NE(dialog.result(), QDialog::Accepted) << "Without a text";
    Type(dialog, "questionText", "Shaft stands out");
    Choose(dialog, AnswerKind::Measure);
    Type(dialog, "questionMin", "20,2");
    Type(dialog, "questionMax", "19.8");
    dialog.accept();
    EXPECT_NE(dialog.result(), QDialog::Accepted) << "The limits are the wrong way round";
    Type(dialog, "questionMin", "1,234");
    dialog.accept();
    EXPECT_NE(dialog.result(), QDialog::Accepted) << "Nobody knows which number this is";
    EXPECT_FALSE(Find<QLabel>(dialog, "questionProblem").text().isEmpty());
    Type(dialog, "questionMin", "19,8");
    Type(dialog, "questionMax", "20.2");
    Type(dialog, "questionUnit", "mm");
    Type(dialog, "questionGage", " CAL-14 ");
    dialog.accept();
    ASSERT_EQ(dialog.result(), QDialog::Accepted);
    const auto& question = *dialog.Question();
    EXPECT_DOUBLE_EQ(question.min.value_or(0), 19.8);
    EXPECT_DOUBLE_EQ(question.max.value_or(0), 20.2);
    EXPECT_EQ(question.gage, "CAL-14");
}

TEST(Questions, OfAStepCanBeOnlyATick) {
    QuestionDialog dialog(std::nullopt, QStringLiteral("Shaft stands out"), nullptr);
    dialog.accept();
    EXPECT_FALSE(dialog.Question());
    Choose(dialog, AnswerKind::Measure);
    dialog.accept();
    ASSERT_TRUE(dialog.Question());
    EXPECT_EQ(dialog.Question()->kind, AnswerKind::Measure);
    EXPECT_TRUE(dialog.Question()->text.empty()) << "It is in the note";
}

TEST(ChecklistEditor, ChangesCopiesOfTheStandard) {
    ChecklistEditor editor({When::UnitEnd, When::UnitStart}, {{"a", "Station 1", {}}}, nullptr);
    const auto& standard = checklists::StandardChecklists()[2];
    editor.AddCopy(standard);
    ASSERT_EQ(editor.Checklists().size(), 1U);
    EXPECT_NE(editor.Checklists()[0].id, standard.id);
    EXPECT_EQ(editor.Checklists()[0].standard, standard.id);

    Question own;
    own.text = "Our own";
    editor.AddQuestion(own);
    const auto count = standard.questions.size() + 1;
    ASSERT_EQ(editor.Checklists()[0].questions.size(), count);
    EXPECT_FALSE(editor.Checklists()[0].questions.back().id.empty());
    Find<QPushButton>(editor, "questionUp").click();
    EXPECT_EQ(editor.Checklists()[0].questions[count - 2].text, "Our own");
    Find<QPushButton>(editor, "removeQuestion").click();
    EXPECT_EQ(editor.Checklists()[0].questions, standard.questions);

    editor.AddEmpty();
    EXPECT_EQ(editor.Checklists().at(1).when, When::UnitEnd);
    EXPECT_NE(editor.Checklists()[1].id, editor.Checklists()[0].id);
    auto& title = Find<QLineEdit>(editor, "checklistTitle");
    title.selectAll();
    title.insert(QStringLiteral("Packing"));
    EXPECT_EQ(editor.Checklists()[1].title, "Packing");
}

TEST(ChecklistEditor, LetsTheAuthorChooseWhatStopsTheWork) {
    ChecklistEditor editor({When::UnitEnd}, {}, nullptr);
    editor.AddCopy(checklists::StandardChecklists()[2]);
    auto* second = Find<QTreeWidget>(editor, "questions").topLevelItem(1);
    EXPECT_EQ(second->checkState(3), Qt::Checked);
    second->setCheckState(3, Qt::Unchecked);
    EXPECT_TRUE(editor.Checklists()[0].questions[0].stop);
    EXPECT_FALSE(editor.Checklists()[0].questions[1].stop);
}

TEST(ChecklistDialog, LetsAnInstructionLeaveOutTheShift) {
    core::Project project;
    project.shiftChecklists.atEnd = false;
    ChecklistDialog dialog(project, nullptr);
    EXPECT_EQ(dialog.Shifts(), project.shiftChecklists);
    EXPECT_TRUE(dialog.Checklists().empty()) << "Nothing is there that the author did not add";
    Find<QCheckBox>(dialog, "atShiftStart").setChecked(false);
    EXPECT_FALSE(dialog.Shifts().atStart);
}

TEST(Gages, NeedAnIdOfTheirOwn) {
    GageTable table(nullptr);
    table.AddGage({"CAL-14", "Caliper", 2099y / 4 / 30, true});
    table.AddGage({"cal-14", "Another", 2001y / 1 / 31, false});
    EXPECT_FALSE(table.Gages());
    auto& cells = Find<QTableWidget>(table, "gages");
    cells.item(1, 0)->setText({});
    EXPECT_FALSE(table.Gages());
    cells.item(1, 0)->setText(QStringLiteral("PG-21"));
    const auto gages = table.Gages();
    ASSERT_TRUE(gages) << gages.error;
    EXPECT_EQ(gages.value.gages.at(0), (checklists::Gage{"CAL-14", "Caliper", 2099y / 4 / 30, true}));
    EXPECT_EQ(gages.value.gages.at(1), (checklists::Gage{"PG-21", "Another", 2001y / 1 / 31, false}));
}

checklists::Record RecordOf(const std::string& unit, const std::string& gage) {
    checklists::Record record;
    record.id = unit;
    record.title = "Final inspection";
    record.finished.utc = std::chrono::sys_days{2026y / 12 / 31};
    record.circumstances = {"Sam", "a", "Shaft support", unit, "", ""};
    record.lines.resize(1);
    record.lines[0].question.text = "Hole";
    record.lines[0].gage = gage;
    record.lines[0].judgement.verdict = checklists::Verdict::Good;
    return record;
}

TEST(RecordsPage, FindsTheUnitsThatAGageHasMeasured) {
    RecordsPage page({{"a", "Station 1", {}}}, nullptr);
    page.SetRecords({{RecordOf("0042", "PG-21"), RecordOf("0043", "CAL-14")}, {}});
    EXPECT_EQ(Find<QTreeWidget>(page, "records").topLevelItem(0)->text(4), "Station 1");
    EXPECT_EQ(page.Shown().size(), 2U);
    Type(page, "recordSearch", "2026-12 pg-21");
    ASSERT_EQ(page.Shown().size(), 1U);
    EXPECT_EQ(page.Shown()[0].circumstances.unit, "0042");
    EXPECT_EQ(Find<QTreeWidget>(page, "recordLines").topLevelItemCount(), 1);

    const QTemporaryDir folder;
    ASSERT_EQ(page.ExportTo(folder.filePath("records.csv")), QString());
    QFile file(folder.filePath("records.csv"));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const auto csv = file.readAll();
    EXPECT_TRUE(csv.contains("0042"));
    EXPECT_FALSE(csv.contains("0043"));
    EXPECT_FALSE(page.ExportTo(folder.filePath("none/records.csv")).isEmpty());
}

TEST(ShopDialog, SavesChecklistsAndGagesForTheShop) {
    const QTemporaryDir folder;
    const auto before = QSettings().value("shopFolder");
    const auto open = [&folder](ShopDialog& dialog) {
        dialog.SetFolder(folder.path());
        dialog.WaitUntilRead();
        QCoreApplication::processEvents();
    };
    ShopDialog dialog({}, nullptr);
    open(dialog);
    dialog.findChild<ChecklistEditor*>()->AddCopy(checklists::StandardChecklists().front());
    dialog.findChild<GageTable*>()->AddGage({"CAL-14", "Caliper", 2099y / 4 / 30, true});
    EXPECT_EQ(dialog.Save(), QString());

    ShopDialog again({}, nullptr);
    open(again);
    EXPECT_EQ(again.findChild<ChecklistEditor*>()->Checklists(), dialog.findChild<ChecklistEditor*>()->Checklists());
    EXPECT_EQ(again.findChild<GageTable*>()->Gages().value.gages.size(), 1U);
    QSettings().setValue("shopFolder", before);
}

} // namespace
