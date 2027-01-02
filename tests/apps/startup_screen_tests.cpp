// The picture that shows while a program starts.
#include "startup_screen.hpp"

#include <gtest/gtest.h>

#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QScreen>
#include <QTest>
#include <QWidget>

#include <memory>

using namespace std::chrono_literals;
using instructor::shared::StartupScreen;

namespace {

const QString kAuthor = QStringLiteral("author");

/// A startup screen in front of the window of a program
struct Started {
    explicit Started(std::chrono::milliseconds shortest = 60s) : screen(kAuthor, QStringLiteral("Version"), shortest) {
        screen.Appear();
        window.show();
        screen.LeaveAfter(*window.windowHandle());
    }
    StartupScreen screen;
    QWidget window;
};

/// What a screen with this text looks like
QImage Shown(const QString& program, const QString& text) {
    StartupScreen screen(program, text, 60s);
    screen.Appear();
    EXPECT_TRUE(QTest::qWaitForWindowExposed(&screen));
    return QGuiApplication::primaryScreen()->grabWindow(screen.winId()).toImage().convertToFormat(QImage::Format_RGB32);
}

int Differences(const QImage& a, const QImage& b, const QRect& area) {
    int count = 0;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        for (int x = area.left(); x <= area.right(); ++x) {
            count += a.pixel(x, y) != b.pixel(x, y) ? 1 : 0;
        }
    }
    return count;
}

TEST(StartupScreen, BothProgramsHaveASharpPicture) {
    for (const char* name : {"author", "operator"}) {
        EXPECT_EQ(QImage(QStringLiteral(":/startup/%1.jpg").arg(QLatin1String(name))).size(), QSize(1640, 960)) << name;
    }
}

TEST(StartupScreen, IsInTheMiddleAndFitsOnTheScreen) {
    const StartupScreen screen(kAuthor, {});
    const QRect free = QGuiApplication::primaryScreen()->availableGeometry();
    EXPECT_TRUE(free.contains(screen.geometry()));
    EXPECT_LE((screen.geometry().center() - free.center()).manhattanLength(), 2);
    EXPECT_NEAR(static_cast<double>(screen.width()) / screen.height(), 820.0 / 480.0, 0.01);
}

TEST(StartupScreen, WritesTheVersionBelowTheName) {
    for (const auto& program : {kAuthor, QStringLiteral("operator")}) {
        const QImage none = Shown(program, {});
        ASSERT_FALSE(none.isNull());
        const double scale = none.width() / 820.0;
        const QRect place = QRectF(30 * scale, 300 * scale, 275 * scale, 36 * scale).toRect();
        // The second one has to shrink. Without a screen, Qt on Windows draws every letter as a wide box, so a longer text would
        // get too small to see there.
        for (const char* text : {"Author, version 2027.12.10", "Author, version 2027.12.10 with a long name"}) {
            const QImage with = Shown(program, QLatin1String(text));
            const int inside = Differences(none, with, place);
            EXPECT_GT(inside, 30) << text;
            EXPECT_EQ(Differences(none, with, with.rect()), inside) << "The text leaves its place: " << text;
        }
    }
}

TEST(StartupScreen, DoesNotHoldUpTheStart) {
    QElapsedTimer timer;
    timer.start();
    const Started started;
    EXPECT_LT(timer.elapsed(), 1000);
    EXPECT_TRUE(started.screen.isVisible());
    EXPECT_TRUE(started.window.isVisible());
}

TEST(StartupScreen, LeavesWhenItsTimeIsOver) {
    const Started started(400ms);
    QTest::qWait(50);
    EXPECT_TRUE(started.screen.isVisible());
    EXPECT_TRUE(QTest::qWaitFor([&] { return !started.screen.isVisible(); }, 2000));
    EXPECT_TRUE(started.window.isVisible());
}

TEST(StartupScreen, LeavesAtOnceAfterASlowStart) {
    StartupScreen screen(kAuthor, {}, 50ms);
    screen.Appear();
    QTest::qWait(100);
    EXPECT_TRUE(screen.isVisible()) << "It stays until the window is there";
    QWidget window;
    window.show();
    screen.LeaveAfter(*window.windowHandle());
    QTest::qWait(20);
    EXPECT_FALSE(screen.isVisible());
}

TEST(StartupScreen, AClickOrAKeySendsItAway) {
    Started clickedItself;
    QTest::mouseClick(&clickedItself.screen, Qt::LeftButton);
    EXPECT_FALSE(clickedItself.screen.isVisible());
    Started clickedWindow;
    QTest::mouseClick(&clickedWindow.window, Qt::LeftButton);
    EXPECT_FALSE(clickedWindow.screen.isVisible());
    Started typed;
    QTest::keyClick(&typed.window, Qt::Key_A);
    EXPECT_FALSE(typed.screen.isVisible());
}

TEST(StartupScreen, ATouchSendsItAway) {
    Started started;
    const std::unique_ptr<QPointingDevice> finger(QTest::createTouchDevice());
    QTest::touchEvent(started.window.windowHandle(), finger.get()).press(1, QPoint(5, 5));
    EXPECT_FALSE(started.screen.isVisible());
}

TEST(StartupScreen, NeverCoversAQuestion) {
    Started started;
    QDialog question(&started.window);
    question.open();
    EXPECT_FALSE(started.screen.isVisible());
}

TEST(StartupScreen, NeverCoversAQuestionBeforeTheWindowIsThere) {
    StartupScreen screen(kAuthor, {}, 60s);
    screen.Appear();
    QDialog question;
    question.open();
    EXPECT_FALSE(screen.isVisible());
    QWidget window;
    window.show();
    screen.LeaveAfter(*window.windowHandle());
    EXPECT_FALSE(screen.isVisible()) << "It does not come back";
}

TEST(StartupScreen, GoesWithTheWindow) {
    Started started;
    started.window.close();
    EXPECT_FALSE(started.screen.isVisible());
}

TEST(StartupScreen, AMissingPictureShowsNothing) {
    StartupScreen screen(QStringLiteral("something"), {});
    screen.Appear();
    EXPECT_FALSE(screen.isVisible());
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QGuiApplication::setQuitOnLastWindowClosed(false);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
