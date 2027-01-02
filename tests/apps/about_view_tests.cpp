#include "about_info.hpp"

#include <gtest/gtest.h>

#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace {

TEST(AboutView, ShowsTheSoftwareAndALicense) {
    const QTemporaryDir folder;
    QFile file(folder.filePath(QStringLiteral("zlib.txt")));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("First line\r\nSecond line\r\nThird line");
    file.close();

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.loadFromModule("Instructor.Tablet", "AboutView");
    const std::unique_ptr<QObject> made(component.create());
    auto* view = qobject_cast<QQuickItem*>(made.get());
    ASSERT_NE(view, nullptr) << component.errorString().toStdString();
    auto* info = view->property("info").value<instructor::tablet::AboutInfo*>();
    ASSERT_NE(info, nullptr);
    info->setProperty("folder", folder.path());
    EXPECT_EQ(info->Licenses(), QStringList{"zlib"});
    QQuickWindow window;
    window.resize(1000, 700);
    view->setParentItem(window.contentItem());
    view->setSize(QSizeF(1000, 700));
    window.show();

    auto* list = view->findChild<QQuickItem*>("aboutList");
    auto* lines = view->findChild<QQuickItem*>("licenseLines");
    ASSERT_TRUE(list != nullptr && lines != nullptr);
    EXPECT_EQ(list->property("count").toInt(), 0) << "Nothing is made before someone opens it";
    ASSERT_TRUE(QMetaObject::invokeMethod(view, "show"));
    EXPECT_GT(list->property("count").toInt(), 15);
    EXPECT_EQ(view->findChild<QQuickItem*>("aboutIcon")->property("status").toInt(), 1) << "The icon is not ready";
    EXPECT_TRUE(list->isVisible());
    EXPECT_EQ(view->findChild<QQuickItem*>("aboutVersion")->property("text").toString(), "Version " + instructor::tablet::AboutInfo::Version());
    auto* logo = view->findChild<QQuickItem*>("aboutLogo");
    ASSERT_NE(logo, nullptr);
    EXPECT_GT(logo->width(), 2 * logo->height()) << "The logo is not ready";
    QTest::qWait(200); // Until the list has its final place
    EXPECT_TRUE(list->property("atYBeginning").toBool()) << "The version is hidden above the list";
    view->setProperty("license", "zlib");
    EXPECT_FALSE(list->isVisible());
    EXPECT_TRUE(lines->isVisible());
    EXPECT_EQ(lines->property("count").toInt(), 3);
    ASSERT_TRUE(QMetaObject::invokeMethod(view, "show"));
    EXPECT_TRUE(list->isVisible()) << "It begins with the list again";
}

} // namespace
