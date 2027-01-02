#include "about.hpp"
#include "about_dialog.hpp"
#include "main_window.hpp"

#include <gtest/gtest.h>

#include <QAction>
#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>

namespace {

using instructor::desktop::AboutDialog;

TEST(AboutDialog, ShowsTheSoftwareAndItsLicenses) {
    const QTemporaryDir folder;
    for (const auto* name : {"vtk", "zlib"}) {
        QFile file(folder.filePath(QStringLiteral("%1.txt").arg(QLatin1String(name))));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write(QByteArray("License of ") + name);
    }
    const AboutDialog dialog(folder.path(), nullptr);
    EXPECT_FALSE(dialog.findChild<QLabel*>("aboutLogo")->pixmap().isNull());
    EXPECT_EQ(dialog.findChild<QLabel*>("version")->text(), "Version " + instructor::shared::VersionText());
    const auto* software = dialog.findChild<QTreeWidget*>("software");
    ASSERT_NE(software, nullptr);
    const auto found = software->findItems("Open CASCADE", Qt::MatchStartsWith);
    ASSERT_FALSE(found.isEmpty());
    EXPECT_TRUE(found.first()->text(2).startsWith("LGPL-2.1"));
    auto* names = dialog.findChild<QListWidget*>("licenses");
    ASSERT_EQ(names->count(), 2);
    const auto* text = dialog.findChild<QPlainTextEdit*>("licenseText");
    EXPECT_EQ(text->toPlainText(), "License of vtk");
    names->setCurrentRow(1);
    EXPECT_EQ(text->toPlainText(), "License of zlib");
}

TEST(AboutDialog, SaysWhereTheLicensesAreWhenThereAreNone) {
    const QTemporaryDir folder;
    const AboutDialog dialog(folder.path(), nullptr);
    EXPECT_TRUE(dialog.findChild<QPlainTextEdit*>("licenseText")->toPlainText().contains("licenses"));
}

TEST(AboutDialog, OpensFromTheMenu) {
    instructor::desktop::MainWindow window;
    bool opened = false;
    QTimer::singleShot(0, [&] {
        if (auto* dialog = qobject_cast<AboutDialog*>(QApplication::activeModalWidget())) {
            opened = true;
            dialog->reject();
        }
    });
    window.findChild<QAction*>("about")->trigger();
    EXPECT_TRUE(opened);
}

} // namespace
