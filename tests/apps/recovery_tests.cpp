// Work that was not saved, after Author has ended without asking. A window that is deleted stands for that, because only
// closing it asks.
#include "instructor/core/project_file.hpp"
#include "main_window.hpp"
#include "recovery.hpp"
#include "step_editor.hpp"
#include "test_files.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTest>
#include <QTimer>

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>

namespace {

namespace fs = std::filesystem;
using instructor::core::Project;
using instructor::desktop::KeptCopy;
using instructor::desktop::MainWindow;
using instructor::test::Box;
using instructor::test::TestFolder;

constexpr int kSoon = 20; // Milliseconds until a copy is made
constexpr int kPatience = 20000;

QString PathOf(const fs::path& path) {
    return QString::fromStdU16String(path.u16string());
}

Project Stand() {
    Project project;
    project.model.name = "Stand";
    project.title = "Stand";
    project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    project.AddStep(0).title = "Plate";
    return project;
}

struct RecoveryTest : testing::Test {
    [[nodiscard]] std::unique_ptr<MainWindow> Author(const QString& wanted = {}) const {
        auto window = std::make_unique<MainWindow>();
        window->StartRecovery(place, kSoon);
        window->OfferRecovery(wanted);
        return window;
    }
    /// How many whole copies there are, whoever uses them
    [[nodiscard]] int Copies() const {
        int count = 0;
        for (const auto& name : QDir(place).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            count += QFile::exists(place + QLatin1Char('/') + name + QStringLiteral("/copy.json")) ? 1 : 0;
        }
        return count;
    }
    [[nodiscard]] bool HasCopies(int count) const {
        return QTest::qWaitFor([&] { return Copies() == count; }, kPatience);
    }
    /// A crash with another title that was not saved. `file` is empty for an instruction without a file.
    void Crash(const QString& title, const QString& file) const {
        const int before = Copies();
        MainWindow window;
        window.StartRecovery(place, kSoon);
        auto project = file.isEmpty() ? Stand() : instructor::core::LoadProject(file.toStdU16String()).value;
        window.ShowProject(std::move(project), file);
        window.SetTitle(title);
        ASSERT_TRUE(HasCopies(before + 1));
    }
    static QMessageBox* Offer(const MainWindow& window) {
        return window.findChild<QMessageBox*>(QStringLiteral("recovery"));
    }
    static void Press(const MainWindow& window, const char* button) {
        ASSERT_NE(Offer(window), nullptr);
        QPointer<QMessageBox> box = Offer(window);
        box->findChild<QPushButton*>(QString::fromLatin1(button))->click();
        QCoreApplication::sendPostedEvents(box, QEvent::DeferredDelete);
    }
    static bool Shows(const MainWindow& window, const char* title) {
        return QTest::qWaitFor([&] { return window.Project().title == title && window.isWindowModified(); }, kPatience);
    }

    const TestFolder folder;
    const QString place = PathOf(folder / "recovery");
};

TEST_F(RecoveryTest, UnsavedChangesComeBackAfterACrash) {
    const auto file = folder / "stand.winst";
    ASSERT_TRUE(instructor::core::SaveProject(Stand(), file));
    Crash(QStringLiteral("Large stand"), PathOf(file));
    EXPECT_EQ(instructor::core::LoadProject(file).value.title, "Stand") << "Nobody asked to save there";

    auto window = Author();
    ASSERT_NE(Offer(*window), nullptr);
    EXPECT_TRUE(Offer(*window)->text().contains(QStringLiteral("Large stand")));
    EXPECT_TRUE(Offer(*window)->informativeText().contains(QStringLiteral("stand.winst")));
    EXPECT_FALSE(Offer(*window)->informativeText().contains(QStringLiteral("another way")));
    Press(*window, "openCopy");
    ASSERT_TRUE(Shows(*window, "Large stand"));
    EXPECT_EQ(window->File(), PathOf(file));
    EXPECT_FALSE(window->HasChangedOnDisk());
    EXPECT_EQ(window->Project().steps.size(), 1U);
    EXPECT_EQ(PartsOf(window->Project().model).size(), 2U);
    EXPECT_EQ(Copies(), 1) << "Until the work is saved, another crash can come";

    ASSERT_EQ(window->SaveTo(window->File()), QString());
    EXPECT_EQ(Copies(), 0);
    EXPECT_EQ(instructor::core::LoadProject(file).value.title, "Large stand");
    window.reset();
    EXPECT_EQ(Offer(*Author()), nullptr);
}

TEST_F(RecoveryTest, UndoDoesNotTakeAnOpenedCopyForSaved) {
    Crash(QStringLiteral("New"), {});
    const auto window = Author();
    Press(*window, "openCopy");
    ASSERT_TRUE(Shows(*window, "New"));
    EXPECT_EQ(window->File(), QString()) << "It never had a file";
    window->SetTitle(QStringLiteral("Newer"));
    window->Undo();
    EXPECT_EQ(window->Project().title, "New");
    EXPECT_TRUE(window->isWindowModified());
    EXPECT_EQ(Copies(), 1);
}

TEST_F(RecoveryTest, SecondCrashKeepsTheNewestState) {
    Crash(QStringLiteral("New"), {});
    {
        const auto window = Author();
        Press(*window, "openCopy");
        ASSERT_TRUE(Shows(*window, "New"));
        window->SetTitle(QStringLiteral("Newer"));
        ASSERT_TRUE(QTest::qWaitFor([&] {
            QFile info(place + QLatin1Char('/') + QDir(place).entryList(QDir::Dirs | QDir::NoDotAndDotDot).value(0) + QStringLiteral("/copy.json"));
            return info.open(QIODevice::ReadOnly) && info.readAll().contains("Newer");
        }, kPatience));
    }
    EXPECT_EQ(Copies(), 1);
    const auto window = Author();
    Press(*window, "openCopy");
    EXPECT_TRUE(Shows(*window, "Newer"));
}

TEST_F(RecoveryTest, NoCopyStaysWithoutUnsavedChanges) {
    const auto window = Author();
    window->ShowProject(Stand(), {});
    QTest::qWait(5 * kSoon);
    EXPECT_EQ(Copies(), 0);
    window->SetTitle(QStringLiteral("New"));
    ASSERT_TRUE(HasCopies(1));
    window->Undo();
    EXPECT_FALSE(window->isWindowModified());
    EXPECT_TRUE(HasCopies(0));
    window->Redo();
    ASSERT_TRUE(HasCopies(1));
    window->ShowProject(Stand(), {});
    EXPECT_TRUE(HasCopies(0));
}

TEST_F(RecoveryTest, WhoDiscardsTheChangesIsNotAskedAgain) {
    const auto window = Author();
    window->ShowProject(Stand(), {});
    window->SetTitle(QStringLiteral("New"));
    ASSERT_TRUE(HasCopies(1));
    window->show();
    const auto answer = [](QMessageBox::StandardButton button) {
        QTimer::singleShot(0, [button] { qobject_cast<QMessageBox*>(QApplication::activeModalWidget())->button(button)->click(); });
    };
    answer(QMessageBox::Cancel);
    EXPECT_FALSE(window->close());
    EXPECT_EQ(Copies(), 1);
    answer(QMessageBox::Discard);
    EXPECT_TRUE(window->close());
    EXPECT_TRUE(HasCopies(0));
}

TEST_F(RecoveryTest, AnotherAuthorAtWorkKeepsItsCopy) {
    const auto window = Author();
    window->ShowProject(Stand(), {});
    window->SetTitle(QStringLiteral("New"));
    ASSERT_TRUE(HasCopies(1));
    EXPECT_EQ(Offer(*Author()), nullptr);
    EXPECT_EQ(Copies(), 1);
}

TEST_F(RecoveryTest, AFileThatChangedSinceIsNotReplacedSilently) {
    const auto file = folder / "stand.winst";
    ASSERT_TRUE(instructor::core::SaveProject(Stand(), file));
    Crash(QStringLiteral("Mine"), PathOf(file));
    auto theirs = Stand();
    theirs.title = "Theirs";
    ASSERT_TRUE(instructor::core::SaveProject(theirs, file));

    const auto window = Author();
    ASSERT_NE(Offer(*window), nullptr);
    EXPECT_TRUE(Offer(*window)->informativeText().contains(QStringLiteral("another way")));
    Press(*window, "openCopy");
    ASSERT_TRUE(Shows(*window, "Mine"));
    EXPECT_TRUE(window->HasChangedOnDisk()) << "So that Save asks";
}

TEST_F(RecoveryTest, TheLinkToTheModelFileStays) {
    const instructor::core::ModelSource source{folder / "models" / "stand.step", "abc", "Top"};
    {
        MainWindow window;
        window.StartRecovery(place, kSoon);
        auto project = Stand();
        project.model.source = source;
        window.ShowProject(std::move(project), {});
        window.SetTitle(QStringLiteral("New"));
        ASSERT_TRUE(HasCopies(1));
    }
    const auto window = Author();
    Press(*window, "openCopy");
    ASSERT_TRUE(Shows(*window, "New"));
    EXPECT_EQ(window->Project().model.source, source);
}

TEST_F(RecoveryTest, EachCopyCanWaitOrBeDeleted) {
    Crash(QStringLiteral("First"), {});
    Crash(QStringLiteral("Second"), {});
    const auto window = Author();
    Press(*window, "keepCopy");
    ASSERT_NE(Offer(*window), nullptr) << "There is one more";
    Press(*window, "deleteCopy");
    EXPECT_EQ(Offer(*window), nullptr);
    EXPECT_EQ(Copies(), 1);
    EXPECT_NE(Offer(*Author()), nullptr);
}

TEST_F(RecoveryTest, TheWantedFileOpensAfterTheQuestion) {
    auto other = Stand();
    other.title = "Other";
    ASSERT_TRUE(instructor::core::SaveProject(other, folder / "other.winst"));
    Crash(QStringLiteral("New"), {});
    const auto window = Author(PathOf(folder / "other.winst"));
    ASSERT_NE(Offer(*window), nullptr);
    Offer(*window)->close(); // Not with a button
    EXPECT_TRUE(QTest::qWaitFor([&] { return window->Project().title == "Other"; }, kPatience));
    EXPECT_EQ(Copies(), 1);
}

TEST_F(RecoveryTest, ADamagedCopyIsExplained) {
    Crash(QStringLiteral("New"), {});
    const QDir inside(place + QLatin1Char('/') + QDir(place).entryList(QDir::Dirs | QDir::NoDotAndDotDot).value(0));
    QFile project(inside.filePath(inside.entryList({QStringLiteral("*.winst")}).value(0)));
    ASSERT_TRUE(project.resize(100));
    const auto window = Author();
    Press(*window, "openCopy");
    EXPECT_TRUE(QTest::qWaitFor([&] { return window->findChild<QMessageBox*>(QStringLiteral("copyProblem")) != nullptr; }, kPatience));
    EXPECT_EQ(Copies(), 1);
}

TEST_F(RecoveryTest, LeftoversWithoutAWholeCopyAreRemoved) {
    ASSERT_TRUE(QDir().mkpath(place + QStringLiteral("/begun")));
    QFile begun(place + QStringLiteral("/begun/copy-1.winst"));
    ASSERT_TRUE(begun.open(QIODevice::WriteOnly));
    begun.close();
    EXPECT_EQ(Offer(*Author()), nullptr);
    EXPECT_FALSE(QDir(place + QStringLiteral("/begun")).exists());
}

TEST_F(RecoveryTest, TheAuthorSeesWhenNoCopyIsPossible) {
    QFile inTheWay(place);
    ASSERT_TRUE(inTheWay.open(QIODevice::WriteOnly));
    inTheWay.close();
    const auto window = Author();
    const auto* label = window->findChild<QLabel*>(QStringLiteral("unprotected"));
    window->ShowProject(Stand(), {});
    EXPECT_TRUE(label->isHidden());
    window->SetTitle(QStringLiteral("New"));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !label->isHidden(); }, kPatience));
    ASSERT_TRUE(inTheWay.remove());
    EXPECT_TRUE(HasCopies(1)) << "It tries again by itself";
    EXPECT_TRUE(QTest::qWaitFor([&] { return label->isHidden(); }, kPatience));
}

} // namespace
