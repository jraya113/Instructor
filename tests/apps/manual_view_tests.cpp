// The screen of Operator that shows the user manual

#include "manual.hpp"
#include "manual_pages.hpp"

#include <QColor>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSignalSpy>

#include <gtest/gtest.h>

#include <memory>

namespace {

using instructor::shared::Manual;
using instructor::tablet::ManualPages;

QString TextOf(const ManualPages& pages, int page) {
    return pages.text(page, 500, QStringLiteral("Arial"), 18, Qt::gray);
}

TEST(ManualPages, HasEveryTopicOnOnePage) {
    const ManualPages pages;
    for (const auto& topic : Manual::BuiltIn().Topics()) {
        const int page = pages.pageOf(topic.id);
        ASSERT_GE(page, 0) << qPrintable(topic.id);
        ASSERT_LT(page, pages.Pages().size());
        EXPECT_TRUE(TextOf(pages, page).contains(topic.title.toHtmlEscaped())) << qPrintable(topic.id);
    }
    EXPECT_EQ(pages.pageOf(QStringLiteral("does-not-exist")), -1);
}

TEST(ManualPages, LinksGetTheColorOfTheScreen) {
    const ManualPages pages;
    const QString text = TextOf(pages, pages.pageOf(QStringLiteral("start")));
    EXPECT_TRUE(text.contains(QStringLiteral("href=\"#operator\"")));
    EXPECT_FALSE(text.contains(QStringLiteral(" color:#")));
}

TEST(ManualView, OpensForOperatorsAndFollowsLinks) {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.loadFromModule("Instructor.Tablet", "ManualView");
    const std::unique_ptr<QObject> made(component.createWithInitialProperties({{QStringLiteral("width"), 1200}, {QStringLiteral("height"), 700}}));
    auto* view = qobject_cast<QQuickItem*>(made.get());
    ASSERT_NE(view, nullptr) << component.errorString().toStdString();
    const ManualPages pages;
    EXPECT_EQ(view->property("page").toInt(), pages.pageOf(QStringLiteral("operator")));
    auto* text = view->findChild<QQuickItem*>(QStringLiteral("manualText"));
    ASSERT_NE(text, nullptr);
    EXPECT_GT(text->height(), 100);

    QMetaObject::invokeMethod(text, "linkActivated", Q_ARG(QString, QStringLiteral("#problems")));
    EXPECT_EQ(view->property("page").toInt(), pages.pageOf(QStringLiteral("problems")));

    const QSignalSpy closed(view, SIGNAL(closed()));
    auto* close = view->findChild<QQuickItem*>(QStringLiteral("manualCloseButton"));
    ASSERT_NE(close, nullptr);
    QMetaObject::invokeMethod(close, "clicked");
    EXPECT_EQ(closed.size(), 1);
}

} // namespace
