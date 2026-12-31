#include "appearance.hpp"
#include "checklist_runner.hpp"
#include "player.hpp"

#include <gtest/gtest.h>

#include <QColor>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>
#include <tuple>

namespace {

using instructor::tablet::ChecklistRunner;
using instructor::tablet::Player;

void FinishWithOk(ChecklistRunner& runner, const QString& handover) {
    while (runner.Left() > 0) {
        const int before = runner.Left();
        runner.okNext();
        ASSERT_LT(runner.Left(), before);
    }
    ASSERT_TRUE(runner.finish(QStringLiteral("Sam"), handover));
}

TEST(ChecklistView, BeginsWithTheNoteOfTheLastShift) {
    const QTemporaryDir shop;
    Player player;
    instructor::core::Project project;
    project.AddStep(0).title = "Plate";
    player.ShowProject(project);
    ChecklistRunner runner;
    runner.SetPlayer(&player);

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.loadFromModule("Instructor.Tablet", "ChecklistView");
    const std::unique_ptr<QObject> made(component.createWithInitialProperties({{QStringLiteral("runner"), QVariant::fromValue(&runner)}}));
    auto* view = qobject_cast<QQuickItem*>(made.get());
    ASSERT_NE(view, nullptr) << component.errorString().toStdString();
    QQuickWindow window;
    window.resize(1000, 500);
    view->setParentItem(window.contentItem());
    view->setSize(QSizeF(1000, 500));
    window.show();
    const auto showWhenOpen = [&] { view->setVisible(runner.IsOpen()); }; // As the app does
    showWhenOpen();
    QObject::connect(&runner, &ChecklistRunner::opened, view, showWhenOpen);
    auto* list = view->findChild<QQuickItem*>(QStringLiteral("questionList"));
    ASSERT_NE(list, nullptr);

    runner.setShopFolder(QUrl::fromLocalFile(shop.path()));
    ASSERT_TRUE(QTest::qWaitFor([&] { return runner.IsOpen(); }));
    FinishWithOk(runner, {});
    runner.endShift();
    ASSERT_TRUE(runner.EndsShift());
    QTest::qWait(50);
    QMetaObject::invokeMethod(list, "positionViewAtEnd"); // As someone who has answered all questions
    QTest::qWait(50);
    ASSERT_FALSE(list->property("atYBeginning").toBool());
    FinishWithOk(runner, QStringLiteral("Oil is empty"));
    ASSERT_TRUE(QTest::qWaitFor([&] { return runner.IsOpen(); }));
    ASSERT_EQ(runner.Handover(), "Oil is empty");
    QTest::qWait(200); // Until the list has its final place
    EXPECT_TRUE(list->property("atYBeginning").toBool()) << "The note is hidden above the list, " << list->property("contentY").toReal() << " instead of "
                                                       << list->property("originY").toReal();
    runner.WaitForShop();
}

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

/// Appearance as the screens of this engine see it
instructor::tablet::Appearance& AppearanceOf(QQmlEngine& engine) {
    return *engine.singletonInstance<instructor::tablet::Appearance*>("Instructor.Tablet", "Appearance");
}

TEST(LookPanel, ChangesTheScreenAtOnceAndRemembersIt) {
    QSettings().clear();
    Player player;
    instructor::core::Project project;
    project.look = {"", 120, "#1f7a43", "", "", "#eaf2ec"};
    player.ShowProject(project);
    {
        QQmlEngine engine;
        auto& look = AppearanceOf(engine);
        EXPECT_EQ(look.Colors().value("accent"), "#1f6fe5") << "The usual look without an instruction";
        look.SetPlayer(&player);
        EXPECT_EQ(look.Colors().value("accent"), "#1f7a43") << "As the author wanted it";
        EXPECT_DOUBLE_EQ(look.TextScale(), 1.2);

        const auto* theme = engine.singletonInstance<QObject*>("Instructor.Tablet", "Theme");
        ASSERT_NE(theme, nullptr);
        for (const auto* name : {"page", "line", "ink", "quiet", "accent", "accentPressed", "accentInk", "emphasis", "warning", "warningStrong", "caution", "cautionStrong", "good", "noteInk"}) {
            EXPECT_EQ(theme->property(name).value<QColor>().name(), look.Colors().value(QLatin1String(name)).toString()) << name;
        }

        QQmlComponent component(&engine);
        component.loadFromModule("Instructor.Tablet", "LookPanel");
        const std::unique_ptr<QObject> made(component.createWithInitialProperties({{QStringLiteral("width"), 400}, {QStringLiteral("maximumHeight"), 2000}}));
        auto* panel = qobject_cast<QQuickItem*>(made.get());
        ASSERT_NE(panel, nullptr) << component.errorString().toStdString();
        const auto click = [panel](const char* name) {
            auto* button = FindItem(panel, QString::fromLatin1(name));
            ASSERT_NE(button, nullptr) << name;
            QMetaObject::invokeMethod(button, "clicked");
        };
        QQuickWindow window;
        panel->setParentItem(window.contentItem());
        click("look-dark");
        EXPECT_EQ(panel->property("color").value<QColor>().rgb(), QColor("#1d242e").rgb());
        click("look-140");
        EXPECT_DOUBLE_EQ(look.TextScale(), 1.68) << "Both the author and the operator enlarge it";
        look.SetMainColor("#4b5563");
        EXPECT_EQ(look.Colors().value("accent"), "#2f74d0") << "Gray buttons could not be seen on black";
        look.SetScheme({});
        EXPECT_EQ(look.Colors().value("accent"), "#4b5563");
        look.SetScheme("contrast");
    }
    QQmlEngine engine;
    EXPECT_EQ(AppearanceOf(engine).Scheme(), "contrast");
    EXPECT_EQ(AppearanceOf(engine).TextPercent(), 140);
    QSettings().clear();
}

TEST(DrawingPanel, BeginsWithThePageThatTheAuthorChose) {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.loadFromModule("Instructor.Tablet", "DrawingPanel");
    const std::unique_ptr<QObject> panel(component.create());
    ASSERT_NE(panel, nullptr) << component.errorString().toStdString();
    const auto drawing = [](int page) { return QVariantMap{{"source", ""}, {"caption", ""}, {"page", page}, {"pages", 3}}; };
    panel->setProperty("drawings", QVariantList{drawing(2)});
    EXPECT_EQ(panel->property("page").toInt(), 2);
    panel->setProperty("drawings", QVariantList{drawing(3), drawing(2)});
    EXPECT_EQ(panel->property("page").toInt(), 3) << "The next step begins with its own page";
    QMetaObject::invokeMethod(panel.get(), "show", Q_ARG(QVariant, 1));
    EXPECT_EQ(panel->property("page").toInt(), 2);
}

TEST(NoteBox, AWarningIsRedAndSaysSo) {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.loadFromModule("Instructor.Tablet", "NoteBox");
    const auto make = [&component](const char* kind) {
        return std::unique_ptr<QObject>(component.createWithInitialProperties(
            {{QStringLiteral("width"), 300}, {QStringLiteral("kind"), QString::fromLatin1(kind)}, {QStringLiteral("text"), QStringLiteral("Wear gloves.")}}));
    };
    const auto colorsOf = AppearanceOf(engine).Colors();
    for (const auto& [kind, heading, color] : {std::tuple{"warning", "Warning", "warningStrong"}, std::tuple{"caution", "Caution", "cautionStrong"}}) {
        const auto note = make(kind);
        auto* item = qobject_cast<QQuickItem*>(note.get());
        ASSERT_NE(item, nullptr) << component.errorString().toStdString();
        const auto* title = FindItem(item, QStringLiteral("noteHeading"));
        ASSERT_NE(title, nullptr);
        EXPECT_EQ(title->property("text").toString(), QString::fromLatin1(heading));
        EXPECT_EQ(title->property("color").value<QColor>().name(), colorsOf.value(QLatin1String(color)).toString());
        EXPECT_GT(title->height(), 0.0);
    }
    const auto hint = make("info");
    EXPECT_FALSE(FindItem(qobject_cast<QQuickItem*>(hint.get()), QStringLiteral("noteHeading"))->isVisible());
}

} // namespace

int main(int argc, char* argv[]) {
    QStandardPaths::setTestModeEnabled(true);
    const QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("InstructorViewTests"));
    QSettings().clear();
    ::testing::InitGoogleTest(&argc, argv);
    const int result = RUN_ALL_TESTS();
    QSettings().clear();
    return result;
}
