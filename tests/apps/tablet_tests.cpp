#include "media_images.hpp"
#include "player.hpp"
#include "test_files.hpp"
#include "voice_input.hpp"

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

TEST(Player, SaysWhichPartsTheModelDoesNotShow) {
    auto project = TwoSteps();
    Player player;
    player.ShowProject(project);
    EXPECT_TRUE(player.NotShown().isEmpty());
    project.model.notShown = {"Shaft:2 (version 80 mm)"};
    player.ShowProject(project);
    EXPECT_TRUE(player.NotShown().contains(QStringLiteral("Shaft:2 (version 80 mm)")));
}

TEST(Player, FixturesAreNoNewParts) {
    auto project = TwoSteps();
    Player player;
    player.ShowProject(project);
    EXPECT_TRUE(player.Fixtures().isEmpty());
    EXPECT_EQ(player.NewParts(), (std::set<std::string>{"Plate"}));
    project.model.fixtures = {"Plate"};
    player.ShowProject(project);
    EXPECT_EQ(player.Fixtures(), QStringList{"Plate"});
    EXPECT_TRUE(player.NewParts().empty());
    EXPECT_EQ(player.MissingParts(), (std::set<std::string>{"Post"}));
}

TEST(Player, TellsWhichPartsAStepHides) {
    auto project = TwoSteps();
    project.steps[1].hidden = {"Plate"};
    Player player;
    player.ShowProject(project);
    EXPECT_TRUE(player.HiddenParts().isEmpty());
    player.next();
    EXPECT_TRUE(player.HiddenParts().contains(QStringLiteral("Plate"))) << qPrintable(player.HiddenParts());
    EXPECT_TRUE(player.MissingParts().empty()) << "It is still a part of the product";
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

TEST(Player, GivesTheDrawingsOfTheStep) {
    auto project = TwoSteps();
    const auto svg = project.AddMedia("plan.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" width="200" height="100"><rect width="200" height="100" fill="red"/></svg>)");
    project.media["bad.pdf"] = "%PDF-1.7";
    using instructor::core::MediaKind;
    project.steps[0].attachments = {{MediaKind::Drawing, svg, "Plan", 7}, {MediaKind::Drawing, "bad.pdf", ""}, {MediaKind::Drawing, "gone.pdf", ""}};
    Player player;
    player.ShowProject(project);
    ASSERT_EQ(player.Drawings().size(), 1) << "Only what can be shown";
    const auto drawing = player.Drawings().at(0).toMap();
    EXPECT_EQ(drawing.value("pages").toInt(), 1);
    EXPECT_EQ(drawing.value("page").toInt(), 1) << "There is no page 7";
    instructor::tablet::MediaImages images;
    images.SetProject(player.Project());
    const auto id = (drawing.value("source").toString() + "1").mid(QStringLiteral("image://media/").size());
    const QImage page = images.requestImage(id, nullptr, {300, 0});
    EXPECT_EQ(page.size(), QSize(300, 150));
    EXPECT_EQ(page.pixelColor(150, 75), QColor(Qt::red));
    EXPECT_TRUE(player.Pictures().isEmpty());
}

TEST(Player, GoesToAStepAndTicksInOrder) {
    auto project = TwoSteps();
    project.steps[1].notes = {{NoteKind::Info, "Look"}, {NoteKind::Check, "Flat?"}, {NoteKind::Check, "Clean?"}};
    Player player;
    player.goTo(0);
    player.ShowProject(project);
    player.goTo(3);
    EXPECT_EQ(player.Step(), 1);
    player.goTo(0);
    EXPECT_EQ(player.Step(), 2) << "The last one";
    player.tickNextCheck();
    EXPECT_EQ(player.DoneChecks(), QList<int>{1});
    player.tickNextCheck();
    player.tickNextCheck();
    EXPECT_EQ(player.OpenChecks(), 0);
    player.goTo(1);
    EXPECT_EQ(player.Step(), 1);
}

TEST(Player, KnowsWhichStepsAreDone) {
    auto project = TwoSteps();
    project.steps[0].notes = {{NoteKind::Check, "Flat?"}};
    project.AddStep(2).title = "Look";
    Player player;
    EXPECT_TRUE(player.StepTitles().isEmpty());
    player.ShowProject(project);
    EXPECT_EQ(player.StepTitles(), (QStringList{"Plate", "Post", "Look"}));
    player.goTo(2);
    EXPECT_TRUE(player.DoneSteps().isEmpty()) << "A check is open";
    player.goTo(1);
    EXPECT_TRUE(player.DoneSteps().isEmpty()) << "Going back finishes nothing";
    player.toggleCheck(0);
    player.goTo(3);
    EXPECT_EQ(player.DoneSteps(), QList<int>{1}) << "The step in between was left out";
    player.ShowProject(project);
    EXPECT_TRUE(player.DoneSteps().isEmpty());
}

TEST(Player, ShowsTheStepsOfOnePlace) {
    auto project = TwoSteps();
    project.AddStep(2).title = "Lid";
    project.stations = {{"a", "Station A", {{"l", "Left"}, {"r", "Right"}}}};
    project.steps[1].station = "a";
    project.steps[1].place = "l";
    project.steps[2].station = "a";
    project.steps[2].place = "r";
    project.steps[2].after = {project.steps[1].id};
    Player player;
    player.ShowProject(project);
    EXPECT_TRUE(player.NeedsPlace());
    EXPECT_EQ(player.Places().size(), 4) << "Left, right, the whole station, and all steps";
    player.choosePlace("a", "r");
    EXPECT_FALSE(player.NeedsPlace());
    EXPECT_EQ(player.PlaceName(), "Station A, Right");
    EXPECT_EQ(player.StepTitles(), (QStringList{"Plate", "Lid"}));
    player.next();
    EXPECT_EQ(player.Step(), 2);
    EXPECT_EQ(player.Position(), 2U);
    EXPECT_EQ(player.StepTitle(), "Lid");
    EXPECT_EQ(player.WaitsFor(), (QStringList{"Post (Station A, Left)"}));
    player.next();
    EXPECT_EQ(player.Step(), 2) << "It is the last one here";
    player.confirmFinished();
    EXPECT_TRUE(player.WaitsFor().isEmpty());
    EXPECT_EQ(player.DoneSteps(), QList<int>{1}) << "Steps of others are not in the list";
    player.choosePlace("a", "l");
    EXPECT_EQ(player.Step(), 1) << "The lid is not for this place";
    player.choosePlace("", "");
    player.goTo(3);
    EXPECT_TRUE(player.WaitsFor().isEmpty());
    player.ShowProject(TwoSteps());
    EXPECT_FALSE(player.NeedsPlace());
    EXPECT_TRUE(player.Places().isEmpty());
    EXPECT_EQ(player.Count(), 2);
}

TEST(Player, NamesThePhasesOfItsSteps) {
    auto project = TwoSteps();
    project.AddStep(2).title = "Lid";
    Player player;
    player.ShowProject(project);
    EXPECT_EQ(player.PhaseStarts(), (QStringList{"", "", ""}));
    EXPECT_EQ(player.Phase(), "");
    project.StartPhase(1, "Finish");
    project.StartPhase(9, "Without steps");
    project.stations = {{"a", "Station A", {}}, {"b", "Station B", {}}};
    project.steps[1].station = "a";
    project.steps[2].station = "b";
    player.ShowProject(project);
    EXPECT_EQ(player.PhaseStarts(), (QStringList{"", "Finish", ""}));
    player.choosePlace("b", "");
    EXPECT_EQ(player.PhaseStarts(), (QStringList{"", "Finish"})) << "The step that it begins with is at another station";
    player.next();
    EXPECT_EQ(player.Phase(), "Finish");
}

TEST(VoiceInput, GivesASignalForEachCommand) {
    using instructor::voice::ParseSpeech;
    instructor::tablet::VoiceInput voice;
    QSignalSpy step(&voice, &instructor::tablet::VoiceInput::stepWanted);
    QSignalSpy panel(&voice, &instructor::tablet::VoiceInput::panelWanted);
    QSignalSpy stop(&voice, &instructor::tablet::VoiceInput::stopWanted);
    voice.Obey(ParseSpeech("Go to step 4."));
    voice.Obey(ParseSpeech("Show tools."));
    ASSERT_EQ(step.count(), 1);
    EXPECT_EQ(step.at(0).at(0).toInt(), 4);
    EXPECT_EQ(panel.at(0).at(0).toString(), "instruction") << "It has the tools";
    voice.setProperty("onlyStop", true);
    voice.Obey(ParseSpeech("Go to step 4."));
    voice.Obey(ParseSpeech("Stop."));
    EXPECT_EQ(step.count(), 1) << "A clip said this";
    EXPECT_EQ(stop.count(), 1);
    voice.setProperty("onlyStop", false);
    voice.Obey(ParseSpeech("Save."));
    EXPECT_FALSE(voice.Status().isEmpty()) << "This is for authors";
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

TEST(Player, ShowsTheNameOfTheGuideAndNotOfTheModel) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.name = "Assembly1";
    project.title = "Assembly1";
    ASSERT_TRUE(SaveProject(project, folder / "Motor guide.winst"));
    Player player;
    const auto shows = [&](const char* file, const QString& title) { // The title changes a moment after the file was read.
        player.open(UrlOf(folder / file));
        return QTest::qWaitFor([&] { return player.Title() == title; }, 20000);
    };
    EXPECT_TRUE(shows("Motor guide.winst", QStringLiteral("Motor guide"))) << player.Title().toStdString();
    project.title = "Mount the motor";
    ASSERT_TRUE(SaveProject(project, folder / "b.winst"));
    EXPECT_TRUE(shows("b.winst", QStringLiteral("Mount the motor"))) << player.Title().toStdString();
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
