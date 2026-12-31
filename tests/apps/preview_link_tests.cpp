// The side of Operator, when it is the preview of Author

#include "checklist_runner.hpp"
#include "player.hpp"
#include "preview_link.hpp"
#include "preview_mode.hpp"
#include "shop_place.hpp"

#include "instructor/core/project_file.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace {

using namespace instructor;
using shared::PreviewRequest;

/// With this test in the place of Author
class PreviewLinkTest : public ::testing::Test {
protected:
    PreviewLinkTest() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("InstructorTests"));
        QSettings().clear();
        shared::SetShopFolder(shop_.path()); // The one of the shop, which the preview must not touch
        shared::SetPreviewFolder(folder_.path());
        EXPECT_TRUE(author_.listen(shared::PreviewSocketOf(folder_.path())));
        checklists_ = std::make_unique<tablet::ChecklistRunner>();
        checklists_->SetPlayer(&player_);
        link_ = std::make_unique<tablet::PreviewLink>();
        link_->SetPlayer(&player_);
        link_->SetChecklists(checklists_.get());
        EXPECT_TRUE(QTest::qWaitFor([this] { return author_.hasPendingConnections(); }));
        toOperator_ = author_.nextPendingConnection();
    }
    ~PreviewLinkTest() override {
        link_.reset();
        checklists_.reset();
        shared::SetPreviewFolder({});
        QSettings().clear();
        QStandardPaths::setTestModeEnabled(false);
        QCoreApplication::setOrganizationName({});
    }

    static core::Project ThreeSteps() {
        core::Project project;
        project.title = "Stand";
        for (const auto* title : {"Plate", "Post", "Cap"}) {
            project.AddStep(project.steps.size()).title = title;
        }
        core::Checklist before;
        before.id = "before";
        before.title = "Before the work";
        before.when = core::When::UnitStart;
        before.Add({}).text = "Clean?";
        project.checklists = {before};
        return project;
    }
    void Ask(const core::Project& project, const QString& file, int step) {
        ASSERT_TRUE(core::SaveProject(project, shared::PathOf(folder_.filePath(file))));
        toOperator_->write(shared::LineOf({file, step}));
        toOperator_->flush();
    }
    [[nodiscard]] bool Shows(const QString& step) {
        return QTest::qWaitFor([&] { return !player_.IsBusy() && player_.StepTitle() == step; });
    }

    QTemporaryDir folder_;
    QTemporaryDir shop_;
    QLocalServer author_;
    QLocalSocket* toOperator_ = nullptr;
    tablet::Player player_;
    std::unique_ptr<tablet::ChecklistRunner> checklists_;
    std::unique_ptr<tablet::PreviewLink> link_;
};

TEST(PreviewRequest, SurvivesTheWayToOperator) {
    const PreviewRequest request{QStringLiteral("preview-1.winst"), 7, QStringLiteral("Motor \"guide\"")};
    EXPECT_EQ(shared::PreviewRequestFrom(shared::LineOf(request)), request);
    EXPECT_FALSE(shared::PreviewRequestFrom("nonsense\n"));
    EXPECT_FALSE(shared::PreviewRequestFrom(R"({"file":"a.winst","step":0})"));
}

TEST_F(PreviewLinkTest, BeginsAtTheStepOfAuthorAsIfTheOnesBeforeWereDone) {
    Ask(ThreeSteps(), QStringLiteral("1.winst"), 3);
    ASSERT_TRUE(Shows(QStringLiteral("Cap")));
    EXPECT_EQ(player_.DoneSteps(), (QList<int>{1, 2}));
    EXPECT_FALSE(checklists_->IsOpen()) << "The checklist before the work belongs to the first step";
}

TEST_F(PreviewLinkTest, ShowsTheChecklistBeforeTheFirstStepAndLetsTheAuthorLeaveIt) {
    Ask(ThreeSteps(), QStringLiteral("1.winst"), 1);
    ASSERT_TRUE(Shows(QStringLiteral("Plate")));
    ASSERT_TRUE(checklists_->IsOpen());
    EXPECT_EQ(checklists_->Title(), "Before the work");
    ASSERT_TRUE(checklists_->CanClose());
    checklists_->close();
    EXPECT_FALSE(checklists_->IsOpen());
}

TEST_F(PreviewLinkTest, FollowsAuthorToTheNewestVersion) {
    auto project = ThreeSteps();
    Ask(project, QStringLiteral("1.winst"), 1);
    const QSignalSpy requested(link_.get(), &tablet::PreviewLink::requested);
    project.steps[1].title = "Long post";
    Ask(project, QStringLiteral("2.winst"), 2); // While it may still read the first one
    ASSERT_TRUE(Shows(QStringLiteral("Long post")));
    EXPECT_GE(requested.count(), 1);
}

TEST_F(PreviewLinkTest, ShowsTheStepsOfAllStations) {
    auto project = ThreeSteps();
    project.stations = {{"s1", "Station 1", {}}, {"s2", "Station 2", {}}};
    project.steps[0].station = "s1";
    project.steps[1].station = "s2";
    Ask(project, QStringLiteral("1.winst"), 2);
    ASSERT_TRUE(Shows(QStringLiteral("Post")));
    EXPECT_FALSE(player_.NeedsPlace());
    EXPECT_EQ(player_.Count(), 3);
    player_.changePlace();
    EXPECT_TRUE(player_.NeedsPlace()) << "The author can still see what one station gets";
}

TEST_F(PreviewLinkTest, LeavesNothingInTheShop) {
    EXPECT_FALSE(checklists_->HasShop());
    EXPECT_FALSE(checklists_->UsesShifts());
    Ask(ThreeSteps(), QStringLiteral("1.winst"), 1);
    ASSERT_TRUE(Shows(QStringLiteral("Plate")));
    checklists_->okNext();
    ASSERT_TRUE(checklists_->finish(QStringLiteral("Sam"), {})) << checklists_->Problem().toStdString();
    checklists_->WaitForShop();
    EXPECT_EQ(checklists::ReadRecords(checklists::RecordsIn(shared::PathOf(folder_.path()))).records.size(), 1U) << "Where Author removes it";
    EXPECT_TRUE(QDir(shop_.path()).isEmpty());

    shared::SetShopFolder(QStringLiteral("elsewhere"));
    shared::SetPreviewFolder({});
    EXPECT_EQ(shared::ShopFolder(), shared::PathOf(shop_.path())) << "The setting of the device is as it was";
}

TEST_F(PreviewLinkTest, SaysWhyAFileCannotBeShown) {
    toOperator_->write(shared::LineOf({QStringLiteral("missing.winst"), 1}));
    EXPECT_TRUE(QTest::qWaitFor([this] { return !player_.Problem().isEmpty(); }));
}

TEST_F(PreviewLinkTest, NoticesThatAuthorHasClosed) {
    QSignalSpy left(link_.get(), &tablet::PreviewLink::authorLeft);
    toOperator_->abort();
    EXPECT_TRUE(QTest::qWaitFor([&] { return left.count() == 1; }));
}

TEST_F(PreviewLinkTest, HasTheNameOfTheInstructionAndNotOfTheTemporaryFile) {
    ASSERT_TRUE(core::SaveProject(ThreeSteps(), shared::PathOf(folder_.filePath(QStringLiteral("1.winst")))));
    toOperator_->write(shared::LineOf({QStringLiteral("1.winst"), 1, QStringLiteral("Motor guide")}));
    ASSERT_TRUE(Shows(QStringLiteral("Plate")));
    EXPECT_EQ(player_.Title(), "Motor guide");
}

} // namespace
