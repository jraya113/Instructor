// The side of Author. This program also plays the part of Operator: it is started a second time and writes down what it gets.

#include "preview.hpp"
#include "preview_mode.hpp"

#include "instructor/core/project_file.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

using namespace instructor;
using desktop::Preview;

constexpr auto kReportSetting = "INSTRUCTOR_TEST_REPORT"; // The file in which it writes that

core::Project TwoSteps() {
    core::Project project;
    project.title = "Stand";
    project.AddStep(0).title = "Plate";
    project.AddStep(1).title = "Post";
    return project;
}

class PreviewTest : public ::testing::Test {
protected:
    PreviewTest() { qputenv(kReportSetting, report_.toUtf8()); }

    /// One line for each request: the folder, the step, and the title of that step in the file
    [[nodiscard]] QStringList Report() const {
        QFile file(report_);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts) : QStringList();
    }
    [[nodiscard]] bool Gets(const QString& ending) const {
        return QTest::qWaitFor([&] { return !Report().isEmpty() && Report().last().endsWith(ending); }, 20000);
    }

    QTemporaryDir folder_;
    QString report_ = folder_.filePath(QStringLiteral("report.txt"));
};

TEST_F(PreviewTest, ShowsWhatIsNotSavedAndKeepsOneWindow) {
    auto project = TwoSteps();
    Preview preview(QCoreApplication::applicationFilePath());
    ASSERT_EQ(preview.Show(project, 1), QString());
    ASSERT_TRUE(Gets(QStringLiteral("|2|Post")));
    project.steps[0].title = "Large plate";
    ASSERT_EQ(preview.Show(project, 0), QString());
    ASSERT_TRUE(Gets(QStringLiteral("|1|Large plate")));
    EXPECT_EQ(Report().filter(QStringLiteral("started")).size(), 1);
}

TEST_F(PreviewTest, GoesWithAuthorAndLeavesNoFiles) {
    QString folder;
    {
        Preview preview(QCoreApplication::applicationFilePath());
        ASSERT_EQ(preview.Show(TwoSteps(), 0), QString());
        ASSERT_TRUE(Gets(QStringLiteral("|1|Plate")));
        folder = Report().last().section(QLatin1Char('|'), 0, 0);
        ASSERT_TRUE(QFileInfo::exists(folder));
    }
    EXPECT_TRUE(Report().contains(QStringLiteral("ended"))) << "By itself";
    EXPECT_FALSE(QFileInfo::exists(folder));
}

TEST_F(PreviewTest, OpensAgainAfterItsWindowWasClosed) {
    auto project = TwoSteps();
    project.steps[0].title = "close"; // The part of the user
    Preview preview(QCoreApplication::applicationFilePath());
    QSignalSpy closed(&preview, &Preview::closed);
    ASSERT_EQ(preview.Show(project, 0), QString());
    ASSERT_TRUE(QTest::qWaitFor([&] { return closed.count() == 1; }, 20000));
    EXPECT_FALSE(preview.IsOpen());
    ASSERT_EQ(preview.Show(project, 1), QString());
    EXPECT_TRUE(Gets(QStringLiteral("|2|Post")));
}

TEST_F(PreviewTest, SaysThatOperatorIsMissing) {
    Preview preview(folder_.filePath(QStringLiteral("nothing.exe")));
    EXPECT_TRUE(preview.Show(TwoSteps(), 0).contains(QStringLiteral("Spark Assembler Operator")));
    EXPECT_FALSE(preview.IsOpen());
}

TEST_F(PreviewTest, SaysThatOperatorDoesNotStart) {
#ifdef Q_OS_WIN
    GTEST_SKIP() << "Windows can open a message of its own about such a file.";
#endif
    QFile file(folder_.filePath(QStringLiteral("broken.exe")));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.close();
    Preview preview(file.fileName());
    QSignalSpy failed(&preview, &Preview::failed);
    ASSERT_EQ(preview.Show(TwoSteps(), 0), QString());
    EXPECT_TRUE(QTest::qWaitFor([&] { return failed.count() == 1; }));
}

int PlayOperator(const QString& folder) {
    const auto write = [](const QString& line) {
        QFile file(qEnvironmentVariable(kReportSetting));
        if (file.open(QIODevice::Append)) {
            file.write(line.toUtf8() + '\n');
        }
    };
    write(QStringLiteral("started"));
    QLocalSocket author;
    QObject::connect(&author, &QLocalSocket::disconnected, qApp, [&write] {
        write(QStringLiteral("ended"));
        QCoreApplication::quit();
    });
    QObject::connect(&author, &QLocalSocket::readyRead, qApp, [&] {
        while (author.canReadLine()) {
            const auto request = shared::PreviewRequestFrom(author.readLine());
            const auto project = core::LoadProject(QDir(folder).filePath(request->file).toStdU16String());
            const auto title = project ? QString::fromStdString(project.value.steps.at(static_cast<std::size_t>(request->step - 1)).title) : QString();
            write(QStringLiteral("%1|%2|%3").arg(folder).arg(request->step).arg(title));
            if (title == QStringLiteral("close")) {
                QCoreApplication::quit();
            }
        }
    });
    author.connectToServer(shared::PreviewSocketOf(folder));
    return QCoreApplication::exec();
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const auto preview = QCoreApplication::arguments().filter(QStringLiteral("--preview="));
    if (!preview.isEmpty()) {
        return PlayOperator(preview.first().section(QLatin1Char('='), 1));
    }
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
