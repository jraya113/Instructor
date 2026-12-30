#include "media_images.hpp"
#include "player.hpp"
#include "test_files.hpp"

#include "instructor/core/project_file.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QImage>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

namespace {

using instructor::core::NoteKind;
using instructor::core::Project;
using instructor::tablet::Player;
using instructor::test::Box;
using instructor::test::TestFolder;

Project TwoSteps() {
    Project project;
    project.title = "Stand";
    project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    auto& first = project.AddStep(0);
    first.title = "Plate";
    first.parts = {"Plate"};
    auto& second = project.AddStep(1);
    second.title = "Post";
    second.parts = {"Post"};
    second.tools = {{"Torque wrench", "25 Nm", 1, {}}};
    second.notes = {{NoteKind::Warning, "Wear gloves."}};
    return project;
}

QUrl UrlOf(const std::filesystem::path& file) {
    return QUrl::fromLocalFile(QString::fromStdU16String(file.u16string()));
}

TEST(Player, GoesThroughTheStepsAndStopsAtBothEnds) {
    Player player;
    EXPECT_EQ(player.Step(), 0);
    player.next();
    player.ShowProject(TwoSteps());
    EXPECT_EQ(player.Step(), 1);
    EXPECT_FALSE(player.HasWarning());
    EXPECT_EQ(player.MissingParts(), (std::set<std::string>{"Post"}));
    player.previous();
    EXPECT_EQ(player.Step(), 1);
    player.next();
    player.next();
    EXPECT_EQ(player.Step(), 2);
    EXPECT_EQ(player.StepTitle(), "Post");
    EXPECT_TRUE(player.HasWarning());
    EXPECT_TRUE(player.MissingParts().empty());
    EXPECT_EQ(player.Tools().at(0).toMap().value("setting"), "25 Nm");
    EXPECT_EQ(player.Notes().at(0).toMap().value("kind"), "warning");
}

TEST(Player, GivesThePicturesOfItsProject) {
    QImage red(40, 30, QImage::Format_RGB888);
    red.fill(Qt::red);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    ASSERT_TRUE(red.save(&buffer, "PNG"));
    auto project = TwoSteps();
    const auto media = project.AddMedia("red.png", bytes.toStdString());
    project.steps[0].attachments = {{instructor::core::MediaKind::Picture, media, "Red"}, {instructor::core::MediaKind::Picture, "gone.png", ""}};

    Player player;
    player.ShowProject(project);
    ASSERT_EQ(player.Pictures().size(), 1) << "A picture without its file is left out";
    const auto source = player.Pictures().at(0).toMap().value("source").toString();
    instructor::tablet::MediaImages images;
    images.SetProject(player.Project());
    const auto id = source.mid(QStringLiteral("image://media/").size());
    EXPECT_EQ(images.requestImage(id, nullptr, {}).size(), QSize(40, 30));
    EXPECT_EQ(images.requestImage(id, nullptr, {20, 0}).size(), QSize(20, 15));
    EXPECT_TRUE(images.requestImage("1/none.png", nullptr, {}).isNull());

    project.steps[0].tools = {{"Clamp", "", 1, media}, {"Brush", "", 1, {}}};
    player.ShowProject(project);
    EXPECT_FALSE(player.Tools().at(0).toMap().value("picture").toString().isEmpty());
    EXPECT_TRUE(player.Tools().at(1).toMap().value("picture").toString().isEmpty());
}

TEST(Player, ChecksAreTickedInTheirStep) {
    auto project = TwoSteps();
    project.steps[0].notes = {{NoteKind::Info, "Look"}, {NoteKind::Check, "Flat?"}, {NoteKind::Check, "Clean?"}};
    Player player;
    player.ShowProject(project);
    QSignalSpy changed(&player, &Player::checksChanged);
    EXPECT_EQ(player.OpenChecks(), 2);
    player.toggleCheck(0);
    player.toggleCheck(7);
    EXPECT_EQ(changed.count(), 0) << "These are no checks";
    player.toggleCheck(1);
    player.toggleCheck(2);
    EXPECT_EQ(player.OpenChecks(), 0);
    player.toggleCheck(2);
    EXPECT_EQ(player.DoneChecks(), QList<int>{1});
    player.next();
    EXPECT_EQ(player.OpenChecks(), 0) << "This step has none";
    EXPECT_TRUE(player.DoneChecks().isEmpty());
    player.previous();
    EXPECT_EQ(player.OpenChecks(), 1) << "The tick is still there";
    player.ShowProject(project);
    EXPECT_EQ(player.OpenChecks(), 2) << "The next product starts anew";
}

TEST(Player, GivesTheClipsOfTheStep) {
    auto project = TwoSteps();
    project.media = {{"a.mp4", "damaged"}, {"b.wav", "damaged"}};
    using instructor::core::MediaKind;
    project.steps[0].attachments = {{MediaKind::Video, "a.mp4", "A"}, {MediaKind::Audio, "b.wav", "B"}, {MediaKind::Audio, "gone.wav", ""}};
    Player player;
    player.ShowProject(project);
    ASSERT_EQ(player.Clips().size(), 2);
    EXPECT_TRUE(player.Clips().at(0).toMap().value("isVideo").toBool());
    EXPECT_FALSE(player.Clips().at(1).toMap().value("isVideo").toBool());
    player.playClip("gone.wav");
    EXPECT_EQ(player.PlayingClip(), QString());
    player.playClip("b.wav");
    EXPECT_TRUE(QTest::qWaitFor([&player] { return !player.ClipProblem().isEmpty(); }, 10000)) << "It cannot be played";
    player.next();
    EXPECT_EQ(player.ClipProblem(), QString()) << "The next step starts anew";
}

TEST(Player, OpensASavedProject) {
    const TestFolder folder;
    ASSERT_TRUE(SaveProject(TwoSteps(), folder / "stand.winst"));
    Player player;
    QSignalSpy shown(&player, &Player::projectChanged);
    player.open(UrlOf(folder / "stand.winst"));
    ASSERT_TRUE(shown.wait(10000)) << player.Problem().toStdString();
    EXPECT_EQ(player.Title(), "Stand");
    EXPECT_EQ(player.Count(), 2);
}

TEST(Player, SaysWhyAFileDoesNotOpenAndKeepsTheOldOne) {
    const TestFolder folder;
    Player player;
    player.ShowProject(TwoSteps());
    QSignalSpy problem(&player, &Player::problemChanged);
    player.open(UrlOf(folder / "none.winst"));
    ASSERT_TRUE(problem.wait(10000));
    EXPECT_TRUE(player.Problem().contains("none.winst"));
    EXPECT_EQ(player.Count(), 2);
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
