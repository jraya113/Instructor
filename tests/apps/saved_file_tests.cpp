// How Author knows the file of an instruction, without a window
#include "saved_file.hpp"

#include "instructor/core/project_file.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace {

using instructor::core::Project;
using instructor::desktop::SavedFile;
using instructor::test::TestFolder;
namespace fs = std::filesystem;

QString PathOf(const fs::path& file) {
    return QString::fromStdU16String(file.u16string());
}

Project Titled(const std::string& title) {
    Project project;
    project.title = title;
    project.AddStep(0).title = title;
    return project;
}

TEST(SavedFile, KnowsWhatItSaved) {
    const TestFolder folder;
    SavedFile file;
    EXPECT_TRUE(file.Path().isEmpty());
    EXPECT_FALSE(file.IsReadOnly());
    EXPECT_FALSE(file.LookAgain().hasChanged) << "There is no file yet";

    const auto path = folder / "pump.winst";
    EXPECT_EQ(file.Save(Titled("Pump"), PathOf(path)), QString());
    EXPECT_EQ(file.Path(), PathOf(path));
    EXPECT_FALSE(file.Mark().empty());
    EXPECT_FALSE(file.LookAgain().hasChanged);
}

TEST(SavedFile, NoticesTheChangesOfOthers) {
    const TestFolder folder;
    const auto path = folder / "pump.winst";
    SavedFile file;
    ASSERT_EQ(file.Save(Titled("Pump"), PathOf(path)), QString());
    ASSERT_TRUE(instructor::core::SaveProject(Titled("Another long title"), path));
    EXPECT_TRUE(file.LookAgain().hasChanged);
    EXPECT_TRUE(file.LookAgain().hasChanged) << "Looking does not make it known";
    file.Set(PathOf(path));
    EXPECT_FALSE(file.LookAgain().hasChanged);
    fs::remove(path);
    EXPECT_FALSE(file.LookAgain().hasChanged) << "Saving simply makes it again";
}

TEST(SavedFile, StaysAtTheOldFileWhenSavingFails) {
    const TestFolder folder;
    const auto path = PathOf(folder / "pump.winst");
    SavedFile file;
    ASSERT_EQ(file.Save(Titled("Pump"), path), QString());
    EXPECT_FALSE(file.Save(Titled("Pump"), PathOf(folder / "no such folder" / "pump.winst")).isEmpty());
    EXPECT_EQ(file.Path(), path);
}

TEST(SavedFile, ComparesTheContentAfterACrash) {
    const TestFolder folder;
    const auto path = folder / "pump.winst";
    SavedFile before;
    ASSERT_EQ(before.Save(Titled("Pump"), PathOf(path)), QString());

    SavedFile after;
    after.Set(PathOf(path), before.Mark());
    EXPECT_FALSE(after.LookAgain().hasChanged);
    after.Set(PathOf(path), "other content");
    EXPECT_TRUE(after.LookAgain().hasChanged);
}

TEST(SavedFile, CountsAChangeDuringTheReading) {
    const TestFolder folder;
    const auto path = folder / "pump.winst";
    ASSERT_TRUE(instructor::core::SaveProject(Titled("Pump"), path));
    const auto state = instructor::core::StateOf(path);
    SavedFile file;
    file.Set(PathOf(path));
    file.WasReadAt(state);
    EXPECT_FALSE(file.LookAgain().hasChanged);

    ASSERT_TRUE(instructor::core::SaveProject(Titled("Another long title"), path));
    file.Set(PathOf(path));
    file.WasReadAt(state);
    EXPECT_TRUE(file.LookAgain().hasChanged);
}

} // namespace
