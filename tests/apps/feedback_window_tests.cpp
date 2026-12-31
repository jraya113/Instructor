// A whole note in the real window of Operator, with the 3D model. Needs a screen, like the tests of the 3D view in Author.

#include "feedback_box.hpp"
#include "player.hpp"
#include "shop_place.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickVTKItem.h>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace {

using namespace instructor;

/// Also finds what a Repeater made, which is no child of `item` for Qt.
QQuickItem* FindItem(QQuickItem* item, const QString& name) {
    if (item->objectName() == name) {
        return item;
    }
    for (auto* child : item->childItems()) {
        if (auto* found = FindItem(child, name)) {
            return found;
        }
    }
    return nullptr;
}

/// With INSTRUCTOR_TEST_PICTURES, the screens go there for a person to look at.
void Keep(QQuickWindow& window, const char* name) {
    if (const auto folder = qEnvironmentVariable("INSTRUCTOR_TEST_PICTURES"); !folder.isEmpty()) {
        window.grabWindow().save(folder + QLatin1Char('/') + QString::fromLatin1(name));
    }
}

TEST(FeedbackInTheWindow, KnowsThePartThatTheOperatorCircles) {
    const QTemporaryDir shop;
    std::filesystem::remove_all(feedback::FeedbackIn(shared::DeviceFolder()));
    QQmlApplicationEngine engine;
    engine.loadFromModule("Instructor.Tablet", "Main");
    ASSERT_FALSE(engine.rootObjects().isEmpty());
    auto& window = *qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    auto& player = *window.findChild<tablet::Player*>();
    auto& box = *window.findChild<tablet::FeedbackBox*>();
    player.open(QUrl::fromLocalFile(QStringLiteral(INSTRUCTOR_SAMPLES "/shaft_support.winst")));
    ASSERT_TRUE(QTest::qWaitFor([&] { return player.HasProject(); }, 20000));
    player.goTo(2);
    shared::SetShopFolder(shop.path());
    box.refresh();
    QTest::qWait(2500); // Until the parts have arrived
    Keep(window, "step.png");
    const auto click = [&](const char* name) {
        auto* item = FindItem(window.contentItem(), QString::fromLatin1(name));
        ASSERT_NE(item, nullptr) << name;
        QTest::mouseClick(&window, Qt::LeftButton, {}, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
    };
    // The button over a large picture covers nothing of it.
    auto* large = FindItem(window.contentItem(), QStringLiteral("pictureView"));
    ASSERT_NE(large, nullptr);
    QImage wide(1600, 900, QImage::Format_RGB32);
    wide.fill(Qt::darkCyan);
    ASSERT_TRUE(wide.save(shop.filePath(QStringLiteral("wide.png"))));
    large->setProperty("picture", QVariantMap{{QStringLiteral("source"), QUrl::fromLocalFile(shop.filePath(QStringLiteral("wide.png")))}, {QStringLiteral("caption"), QStringLiteral("Wide")}});
    QTest::qWait(300);
    Keep(window, "picture.png");
    const auto placeOf = [&](const char* name) {
        auto* item = FindItem(window.contentItem(), QString::fromLatin1(name));
        return item ? item->mapRectToScene(item->boundingRect()) : QRectF();
    };
    EXPECT_FALSE(placeOf("reportAboveButton").isEmpty());
    EXPECT_FALSE(placeOf("reportAboveButton").intersects(placeOf("largePicture")));
    large->setProperty("picture", QVariant(QMetaType(QMetaType::Nullptr)));

    click("reportButton");
    ASSERT_TRUE(box.IsOpen());
    QTest::qWait(200);

    // Around the middle of the model, which is behind the middle of the picture
    auto* picture = FindItem(window.contentItem(), QStringLiteral("markedPicture"));
    ASSERT_NE(picture, nullptr);
    const auto middle = picture->mapToScene(QPointF(picture->width() / 2, picture->height() / 2));
    const auto around = [&middle](int degrees) {
        const double angle = degrees * 3.14159265 / 180.0;
        return QPointF(middle.x() + 45 * std::cos(angle), middle.y() + 35 * std::sin(angle)).toPoint();
    };
    QTest::mousePress(&window, Qt::LeftButton, {}, around(0));
    for (int degrees = 10; degrees <= 360; degrees += 10) {
        QTest::mouseMove(&window, around(degrees));
    }
    QTest::mouseRelease(&window, Qt::LeftButton, {}, around(360));
    QTest::qWait(200);
    Keep(window, "circled.png");
    ASSERT_TRUE(QTest::qWaitFor([&] { return !FindItem(window.contentItem(), QStringLiteral("feedbackView"))->property("about").value<QJSValue>().property("length").toInt() == 0; }))
        << "The part under the circle is not known";
    click("kind-order");
    FindItem(window.contentItem(), QStringLiteral("feedbackText"))->setProperty("text", "Put this in before the bearing.");
    QTest::qWait(200);
    Keep(window, "note.png");
    click("sendFeedbackButton");
    EXPECT_FALSE(box.IsOpen()) << box.Problem().toStdString();
    ASSERT_TRUE(QTest::qWaitFor([&] { return box.Notes().size() == 1 && !box.Notes().at(0).toMap().value("waits").toBool(); }));
    QTest::qWait(200);
    Keep(window, "sent.png");

    const auto found = feedback::ReadFeedback(feedback::FeedbackIn(shared::ShopFolder()));
    ASSERT_EQ(found.messages.size(), 1U);
    const auto& note = found.messages[0].note;
    ASSERT_EQ(note.about.size(), 1U);
    const auto parts = PartsOf(player.Project()->model);
    EXPECT_TRUE(std::ranges::any_of(parts, [&](const auto* part) { return part->name == note.about[0]; })) << note.about[0];
    EXPECT_TRUE(note.hasPicture);
    EXPECT_EQ(note.stepNumber, 2);
    if (const auto folder = qEnvironmentVariable("INSTRUCTOR_TEST_PICTURES"); !folder.isEmpty()) {
        std::filesystem::copy(shared::ShopFolder(), shared::PathOf(folder + QStringLiteral("/shop")), std::filesystem::copy_options::recursive);
    }
}

/// Two steps, both with a drawing and the second with a warning
core::Project WithDrawings(const QTemporaryDir& folder) {
    QImage sheet(800, 500, QImage::Format_RGB32);
    sheet.fill(Qt::white);
    const auto file = folder.filePath(QStringLiteral("sheet.png"));
    EXPECT_TRUE(sheet.save(file));
    QFile in(file);
    EXPECT_TRUE(in.open(QIODevice::ReadOnly));
    core::Project project;
    project.media = {{"sheet.png", in.readAll().toStdString()}};
    for (const auto* title : {"Plate", "Post"}) {
        auto& step = project.AddStep(project.steps.size());
        step.title = title;
        step.text = "Put it on the table.";
        step.attachments = {{core::MediaKind::Drawing, "sheet.png", "Sheet"}};
    }
    project.steps[1].notes = {{core::NoteKind::Warning, "Wear gloves."}, {core::NoteKind::Caution, "It is hot."}};
    return project;
}

TEST(OperatorWindow, ShowsTheInstructionBesideTheDrawing) {
    shared::SetShopFolder({}); // Another test had one, and no checklist of a shift should come here.
    const QTemporaryDir folder;
    QQmlApplicationEngine engine;
    engine.loadFromModule("Instructor.Tablet", "Main");
    ASSERT_FALSE(engine.rootObjects().isEmpty());
    auto& window = *qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    window.resize(1280, 800);
    auto& player = *window.findChild<tablet::Player*>();
    player.ShowProject(WithDrawings(folder));
    QTest::qWait(200);
    auto* text = FindItem(window.contentItem(), QStringLiteral("instructionPanel"));
    auto* drawing = FindItem(window.contentItem(), QStringLiteral("drawingPanel"));
    auto* button = FindItem(window.contentItem(), QStringLiteral("drawingButton"));
    ASSERT_TRUE(text && drawing && button);
    EXPECT_TRUE(text->isVisible());
    EXPECT_FALSE(drawing->isVisible());
    QMetaObject::invokeMethod(button, "clicked");
    QTest::qWait(300);
    EXPECT_TRUE(text->isVisible()) << "The drawing takes no words away";
    EXPECT_TRUE(drawing->isVisible());
    const auto placeOf = [](const QQuickItem* item) { return item->mapRectToScene(item->boundingRect()); };
    EXPECT_FALSE(placeOf(text).intersects(placeOf(drawing)));
    player.next();
    QTest::qWait(300);
    EXPECT_TRUE(text->isVisible() && drawing->isVisible()) << "Also with a warning";
    Keep(window, "drawing and text.png");

    window.resize(700, 1000); // No room for both
    QTest::qWait(300);
    EXPECT_NE(text->isVisible(), drawing->isVisible());
    QMetaObject::invokeMethod(button, "clicked");
    QTest::qWait(300);
    EXPECT_NE(text->isVisible(), drawing->isVisible());
    Keep(window, "narrow.png");
}

TEST(OperatorWindow, TellsWhatBecameOfTheUnit) {
    shared::SetShopFolder({}); // Another test had one, and no checklist of a shift should come here.
    const QTemporaryDir folder;
    QQmlApplicationEngine engine;
    engine.loadFromModule("Instructor.Tablet", "Main");
    ASSERT_FALSE(engine.rootObjects().isEmpty());
    auto& window = *qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    auto& player = *window.findChild<tablet::Player*>();
    player.ShowProject(WithDrawings(folder));
    auto* told = FindItem(window.contentItem(), QStringLiteral("unitResult"));
    ASSERT_NE(told, nullptr);
    EXPECT_FALSE(told->isVisible());
    player.next();
    QMetaObject::invokeMethod(&window, "finishUnit");
    QTest::qWait(200);
    EXPECT_EQ(player.Step(), 1);
    EXPECT_TRUE(told->isVisible());
    EXPECT_TRUE(told->property("text").toString().contains(QStringLiteral("finished")));
    Keep(window, "finished.png");
    player.next();
    QTest::qWait(50);
    EXPECT_FALSE(told->isVisible());
}

/// A damaged video, because the reason why it does not play only comes when Operator has tried.
TEST(VideoInTheWindow, IsPlayed) {
    core::Project project;
    project.AddStep(0).title = "Plate";
    project.media = {{"a.mp4", "damaged"}};
    project.steps[0].attachments = {{core::MediaKind::Video, "a.mp4", "A"}};
    QQmlApplicationEngine engine;
    engine.loadFromModule("Instructor.Tablet", "Main");
    ASSERT_FALSE(engine.rootObjects().isEmpty());
    auto& window = *qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    auto& player = *window.findChild<tablet::Player*>();
    player.ShowProject(project);
    window.setProperty("shownVideo", player.Clips().at(0));
    EXPECT_TRUE(QTest::qWaitFor([&] { return !player.ClipProblem().isEmpty(); }, 10000));
    const auto* text = FindItem(window.contentItem(), QStringLiteral("videoText"));
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(text->property("text").toString(), player.ClipProblem());
}

} // namespace

int main(int argc, char* argv[]) {
    QQuickVTKItem::setGraphicsApi(); // As the app does
    QStandardPaths::setTestModeEnabled(true);
    const QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("InstructorFeedbackWindowTests"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QSettings().clear();
    ::testing::InitGoogleTest(&argc, argv);
    const int result = RUN_ALL_TESTS();
    QSettings().clear();
    return result;
}
