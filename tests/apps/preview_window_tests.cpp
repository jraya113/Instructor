// Author opens the real Operator as its preview. Needs a screen.

#include "main_window.hpp"
#include "preview.hpp"
#include "step_editor.hpp"

#include <gtest/gtest.h>

#include <QAction>
#include <QApplication>
#include <QListWidget>
#include <QMessageBox>
#include <QScreen>
#include <QSettings>
#include <QSignalSpy>
#include <QStyleFactory>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QTest>
#include <QVTKOpenGLNativeWidget.h>

namespace {

using namespace instructor;

TEST(PreviewWindow, OpensTheRealOperatorAndClosesWithAuthor) {
    desktop::MainWindow window;
    auto* action = window.findChild<QAction*>(QStringLiteral("preview"));
    ASSERT_NE(action, nullptr);
    EXPECT_FALSE(action->isEnabled()) << "There is nothing to preview";
    window.show();
    QSignalSpy opened(&window, &desktop::MainWindow::opened);
    window.OpenFile(QStringLiteral(INSTRUCTOR_SAMPLES "/shaft_support.winst"));
    ASSERT_TRUE(QTest::qWaitFor([&] { return opened.count() == 1; }, 20000));
    window.ShowStep(1);
    ASSERT_TRUE(action->isEnabled());
    action->trigger();
    auto* preview = window.findChild<desktop::Preview*>();
    ASSERT_NE(preview, nullptr);
    QTest::qWait(6000);
    EXPECT_TRUE(preview->IsOpen());
    EXPECT_EQ(window.findChild<QMessageBox*>(QStringLiteral("noPreview")), nullptr);
    if (const auto folder = qEnvironmentVariable("INSTRUCTOR_TEST_PICTURES"); !folder.isEmpty()) { // For a person to look at
        window.grab().save(folder + QStringLiteral("/preview_author.png"));
        QGuiApplication::primaryScreen()->grabWindow(0).save(folder + QStringLiteral("/preview.png"));
        window.ShowStep(3);
        action->trigger();
        QTest::qWait(6000);
        QGuiApplication::primaryScreen()->grabWindow(0).save(folder + QStringLiteral("/preview_updated.png"));
    }
    EXPECT_FALSE(window.isWindowModified()) << "Looking changes nothing";
}

} // namespace

int main(int argc, char* argv[]) {
    QSurfaceFormat format = QVTKOpenGLNativeWidget::defaultFormat(); // As the app does
    format.setSamples(0);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc, argv);
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    const QTemporaryDir settings;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
