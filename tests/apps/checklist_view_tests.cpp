#include "checklist_runner.hpp"
#include "player.hpp"

#include <gtest/gtest.h>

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
