// The window of Author that shows the user manual

#include "main_window.hpp"
#include "manual.hpp"
#include "manual_window.hpp"

#include <QAction>
#include <QLineEdit>
#include <QScrollBar>
#include <QTest>
#include <QTextBrowser>
#include <QTreeWidget>

#include <gtest/gtest.h>

namespace {

using instructor::desktop::MainWindow;
using instructor::desktop::ManualWindow;
using instructor::shared::Manual;

struct Shown {
    ManualWindow window{Manual::BuiltIn()};
    QTreeWidget* contents = window.findChild<QTreeWidget*>(QStringLiteral("manualContents"));
    QLineEdit* search = window.findChild<QLineEdit*>(QStringLiteral("manualSearch"));
    QTextBrowser* text = window.findChild<QTextBrowser*>(QStringLiteral("manualText"));

    Shown() { window.show(); }
};

TEST(ManualWindow, OpensAtItsBeginning) {
    ManualWindow window{Manual::BuiltIn()};
    window.show();
    for (int i = 0; i < 5; ++i) {
        QApplication::processEvents(); // The text gets its place only when the window is shown.
    }
    const auto& bar = *window.findChild<QTextBrowser*>("manualText")->verticalScrollBar();
    EXPECT_GT(bar.maximum(), 0);
    EXPECT_EQ(bar.value(), 0);
}

TEST(ManualWindow, GoesToEveryTopic) {
    Shown shown;
    const auto& topics = Manual::BuiltIn().Topics();
    int before = -1;
    for (const auto& topic : topics) {
        shown.window.ShowTopic(topic.id);
        EXPECT_EQ(shown.window.Topic(), topic.id);
        ASSERT_NE(shown.contents->currentItem(), nullptr) << qPrintable(topic.id);
        EXPECT_EQ(shown.contents->currentItem()->text(0), topic.title);
        const int now = shown.text->verticalScrollBar()->value();
        EXPECT_GE(now, before) << "The link to " << qPrintable(topic.id) << " leads to a wrong place";
        before = now;
    }
    EXPECT_GT(before, 1000);
}

TEST(ManualWindow, ShowsWhatTheSearchFinds) {
    Shown shown;
    shown.window.ShowTopic(QStringLiteral("operator"));
    shown.search->setText(QStringLiteral("gage calibration"));
    ASSERT_GT(shown.contents->topLevelItemCount(), 0);
    EXPECT_LT(shown.contents->topLevelItemCount(), static_cast<int>(Manual::BuiltIn().Topics().size()));
    auto* found = shown.contents->topLevelItem(0);
    shown.contents->setCurrentItem(found);
    EXPECT_EQ(shown.window.Topic(), found->data(0, Qt::UserRole).toString());

    shown.search->setText(QStringLiteral("xyzzy"));
    ASSERT_EQ(shown.contents->topLevelItemCount(), 1);
    EXPECT_EQ(shown.contents->topLevelItem(0)->flags(), Qt::NoItemFlags);

    shown.search->clear();
    ASSERT_NE(shown.contents->currentItem(), nullptr);
    EXPECT_EQ(shown.contents->currentItem()->data(0, Qt::UserRole).toString(), shown.window.Topic());
}

TEST(ManualWindow, FollowsLinksInTheText) {
    Shown shown;
    emit shown.text->anchorClicked(QUrl(QStringLiteral("#operator")));
    EXPECT_EQ(shown.window.Topic(), QStringLiteral("operator"));
    shown.window.ShowTopic(QStringLiteral("does-not-exist"));
    EXPECT_EQ(shown.window.Topic(), QStringLiteral("operator"));
}

TEST(ManualWindow, OpensOnceFromTheHelpMenu) {
    MainWindow window;
    auto* action = window.findChild<QAction*>(QStringLiteral("manual"));
    ASSERT_NE(action, nullptr);
    EXPECT_EQ(action->shortcut(), QKeySequence(Qt::Key_F1));
    action->trigger();
    window.OpenManual(QStringLiteral("shortcuts"));
    const auto manuals = window.findChildren<ManualWindow*>();
    ASSERT_EQ(manuals.size(), 1);
    EXPECT_TRUE(manuals.first()->isVisible());
    EXPECT_EQ(manuals.first()->Topic(), QStringLiteral("shortcuts"));
}

} // namespace
