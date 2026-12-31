#include "checklist_runner.hpp"
#include "player.hpp"

#include "instructor/checklists/standard.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

namespace {

using instructor::checklists::Record;
using instructor::checklists::RecordsIn;
using instructor::checklists::StandardChecklists;
using instructor::core::AnswerKind;
using instructor::core::Checklist;
using instructor::core::NoteKind;
using instructor::core::Project;
using instructor::core::Question;
using instructor::core::When;
using instructor::tablet::ChecklistRunner;
using instructor::tablet::Player;

/// Settings and records of their own for each test
class Checklists : public ::testing::Test {
protected:
    Checklists() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("InstructorTests"));
        Clear();
        runner_.emplace();
        runner_->SetPlayer(&player_);
    }
    ~Checklists() override {
        runner_.reset();
        Clear();
        QStandardPaths::setTestModeEnabled(false);
        QCoreApplication::setOrganizationName({});
    }

    static QDir Device() { return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)); }
    static void Clear() {
        QSettings().clear();
        Device().removeRecursively();
    }
    static std::filesystem::path PathOf(const QString& text) { return text.toStdU16String(); }

    static Project TwoSteps() {
        Project project;
        project.title = "Stand";
        project.AddStep(0).title = "Plate";
        auto& second = project.AddStep(1);
        second.title = "Post";
        second.tools = {{"Torque wrench", "25 Nm", 1, {}}};
        Question height;
        height.id = "height";
        height.kind = AnswerKind::Measure;
        height.max = 5.1;
        second.notes = {{NoteKind::Check, "Straight?"}, {NoteKind::Check, "Height", height}};
        return project;
    }
    static Checklist Inspection(When when) {
        Checklist checklist;
        checklist.id = when == When::UnitStart ? "first" : "last";
        checklist.title = "Inspection";
        checklist.when = when;
        checklist.Add({}).kind = AnswerKind::Text;
        checklist.Add({}).text = "Clean?";
        return checklist;
    }
    std::vector<Record> Records() {
        runner_->WaitForShop();
        return instructor::checklists::ReadRecords(RecordsIn(PathOf(shop_.isEmpty() ? Device().path() : shop_))).records;
    }
    /// Says OK to everything.
    void SayOk() {
        while (runner_->Left() > 0) {
            const int before = runner_->Left();
            runner_->okNext();
            ASSERT_LT(runner_->Left(), before);
        }
    }

    Player player_;
    std::optional<ChecklistRunner> runner_;
    QString shop_; // Empty while the test has no shop folder
};

TEST_F(Checklists, StayAwayWithoutAny) {
    auto project = TwoSteps();
    project.steps[1].notes.clear();
    player_.ShowProject(project);
    EXPECT_FALSE(runner_->IsOpen());
    player_.next();
    runner_->finishUnit();
    EXPECT_FALSE(runner_->IsOpen());
    EXPECT_EQ(player_.Step(), 1) << "The next unit begins";
    EXPECT_TRUE(player_.DoneSteps().isEmpty());
}

TEST_F(Checklists, AskForTheMeasurementOfAStep) {
    player_.ShowProject(TwoSteps());
    player_.next();
    EXPECT_TRUE(player_.Notes().at(1).toMap().value("asks").toBool());
    EXPECT_EQ(player_.Notes().at(1).toMap().value("limits"), "at most 5.1");
    player_.toggleCheck(1);
    player_.tickNextCheck();
    player_.tickNextCheck();
    EXPECT_EQ(player_.DoneChecks(), QList<int>{0}) << "A tick is not enough for a measurement";
    runner_->askForStep();
    ASSERT_TRUE(runner_->IsOpen());
    EXPECT_TRUE(runner_->CanClose());
    EXPECT_EQ(runner_->Questions().at(0).toMap().value("text"), "Height");
    runner_->setValue(0, "6");
    EXPECT_EQ(runner_->Answers().at(0).toMap().value("verdict"), "bad");
    EXPECT_FALSE(runner_->finish("Sam", {}));
    EXPECT_FALSE(runner_->Problem().isEmpty());
    runner_->setValue(0, "5");
    EXPECT_TRUE(runner_->Problem().isEmpty()) << "It is answered now";
    EXPECT_FALSE(runner_->finish(" ", {}));
    EXPECT_FALSE(runner_->Problem().isEmpty());
    EXPECT_TRUE(runner_->finish("Sam", {}));
    EXPECT_FALSE(runner_->IsOpen());
    EXPECT_EQ(player_.OpenChecks(), 0);
    ASSERT_EQ(Records().size(), 1U);
    EXPECT_EQ(Records()[0].when, When::Step);
    EXPECT_EQ(Records()[0].lines[0].answer.value, "5");
}

TEST_F(Checklists, ComeBeforeAndAfterEachUnit) {
    auto project = TwoSteps();
    project.steps[1].notes.clear();
    project.checklists = {Inspection(When::UnitEnd), Inspection(When::UnitStart)};
    player_.ShowProject(project);
    ASSERT_TRUE(runner_->IsOpen());
    EXPECT_FALSE(runner_->CanClose()) << "The work waits for it";
    runner_->setValue(0, "0042");
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", {}));
    EXPECT_FALSE(runner_->IsOpen());

    player_.goTo(2);
    player_.goTo(1);
    runner_->finishUnit();
    EXPECT_FALSE(runner_->IsOpen());
    EXPECT_NE(runner_->Problem().indexOf("Post"), -1) << "This step is not done";
    player_.next();
    runner_->finishUnit();
    ASSERT_TRUE(runner_->IsOpen());
    EXPECT_EQ(runner_->Answers().at(0).toMap().value("value"), "0042") << "Nobody types the number twice";
    EXPECT_EQ(runner_->OperatorName(), "Sam");
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", {}));
    ASSERT_EQ(Records().size(), 2U);
    EXPECT_EQ(Records()[0].circumstances.unit, "0042");
    EXPECT_EQ(player_.Step(), 1);
    ASSERT_TRUE(runner_->IsOpen()) << "The next unit begins with its own checklist";
    EXPECT_EQ(runner_->Answers().at(0).toMap().value("value"), "");
}

TEST_F(Checklists, OfAShiftUseTheShopFolder) {
    const QTemporaryDir shop;
    shop_ = shop.path();
    player_.ShowProject(TwoSteps());
    runner_->setShopFolder(QUrl::fromLocalFile(shop.path()));
    ASSERT_TRUE(QTest::qWaitFor([this] { return runner_->IsOpen(); }));
    EXPECT_EQ(runner_->Title(), "Start of shift");
    EXPECT_EQ(runner_->Questions().at(0).toMap().value("text"), "Torque wrench, 25 Nm") << "The tool of the second step";
    EXPECT_FALSE(runner_->ShiftRuns());
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", {}));
    EXPECT_TRUE(runner_->ShiftRuns());
    EXPECT_FALSE(runner_->IsOpen());

    runner_->endShift();
    ASSERT_TRUE(runner_->IsOpen());
    EXPECT_TRUE(runner_->EndsShift());
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", "Oil is empty"));
    ASSERT_TRUE(QTest::qWaitFor([this] { return runner_->IsOpen(); }));
    EXPECT_EQ(runner_->Title(), "Start of shift");
    EXPECT_EQ(runner_->Handover(), "Oil is empty");
    EXPECT_TRUE(QTest::qWaitFor([this] { return Records().size() == 2; })) << "In the shop folder";
}

TEST_F(Checklists, OfAShiftStayAwayWhenTheInstructionLeavesThemOut) {
    const QTemporaryDir shop;
    shop_ = shop.path();
    auto project = TwoSteps();
    project.shiftChecklists = {false, false};
    player_.ShowProject(project);
    EXPECT_FALSE(runner_->UsesShifts());
    runner_->setShopFolder(QUrl::fromLocalFile(shop.path()));
    runner_->WaitForShop();
    QTest::qWait(50);
    EXPECT_FALSE(runner_->IsOpen());

    project.shiftChecklists = {true, false};
    player_.ShowProject(project);
    ASSERT_TRUE(QTest::qWaitFor([this] { return runner_->IsOpen(); })) << "Another instruction asks for the start";
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", {}));
    EXPECT_TRUE(runner_->ShiftRuns());
    runner_->endShift();
    EXPECT_FALSE(runner_->EndsShift());
    EXPECT_FALSE(runner_->ShiftRuns()) << "It ends without a checklist";
}

TEST_F(Checklists, OfAnotherFileTakeThePlaceOfTheOpenOne) {
    auto project = TwoSteps();
    project.checklists = {Inspection(When::UnitStart)};
    player_.ShowProject(project);
    ASSERT_TRUE(runner_->IsOpen());
    player_.ShowProject(TwoSteps());
    EXPECT_FALSE(runner_->IsOpen());
}

TEST_F(Checklists, SayWhereTheRecordOfTheUnitIs) {
    auto project = TwoSteps();
    project.steps[1].notes.clear();
    project.checklists = {Inspection(When::UnitEnd)};
    player_.ShowProject(project);
    EXPECT_EQ(runner_->Result(), QString());
    player_.next();
    runner_->finishUnit();
    ASSERT_TRUE(runner_->IsOpen());
    EXPECT_EQ(runner_->Result(), QString()) << "It is not finished yet";
    runner_->setValue(0, "0042");
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", {}));
    EXPECT_EQ(player_.Step(), 1);
    runner_->WaitForShop();
    EXPECT_TRUE(runner_->Result().contains("0042")) << runner_->Result().toStdString();
    EXPECT_TRUE(runner_->Result().contains("on this device: ")) << runner_->Result().toStdString();
    EXPECT_TRUE(runner_->Result().contains(QDir::toNativeSeparators(Device().path()))) << runner_->Result().toStdString();
    player_.next();
    EXPECT_EQ(runner_->Result(), QString()) << "The work goes on";
}

TEST_F(Checklists, SayThatTheRecordIsInTheShopFolder) {
    const QTemporaryDir shop;
    auto project = TwoSteps();
    project.steps[1].notes.clear();
    project.checklists = {Inspection(When::UnitEnd)};
    project.shiftChecklists = {false, false};
    player_.ShowProject(project);
    runner_->setShopFolder(QUrl::fromLocalFile(shop.path()));
    runner_->WaitForShop();
    player_.next();
    runner_->finishUnit();
    ASSERT_TRUE(runner_->IsOpen());
    runner_->setValue(0, "0042");
    SayOk();
    ASSERT_TRUE(runner_->finish("Sam", {}));
    EXPECT_TRUE(QTest::qWaitFor([this] { return runner_->Result().contains("in the shop folder: "); })) << runner_->Result().toStdString();
    runner_->forgetResult();
    EXPECT_EQ(runner_->Result(), QString());
}

TEST_F(Checklists, SayThatNothingWasRecorded) {
    auto project = TwoSteps();
    project.steps[1].notes.clear();
    player_.ShowProject(project);
    player_.next();
    runner_->finishUnit();
    EXPECT_TRUE(runner_->Result().contains("Nothing was recorded")) << runner_->Result().toStdString();
}

} // namespace
