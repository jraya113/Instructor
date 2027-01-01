#include "instructor/core/project_copy.hpp"
#include "instructor/core/project_file.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

namespace {

using namespace instructor;
using core::Project;
using core::ProjectCopier;

Project Stand() {
    Project project;
    project.title = "Stand";
    project.model.roots = {{"", "Plate", test::Box(50, 50, 5), std::nullopt, {}},
                           {"", "Top", {}, std::nullopt, {{"", "Post", test::Box(5, 5, 30), std::nullopt, {}}}}};
    AssignIdsFromNames(project.model);
    project.AddStep(0).parts = {"Plate"};
    project.media["old.png"] = "picture";
    project.RemoveUnusedMedia();
    return project;
}

TEST(ProjectCopier, TheCopyHasEverythingButShapesOfItsOwn) {
    const auto project = Stand();
    ProjectCopier copier;
    const auto copy = copier.Copy(project);
    ASSERT_TRUE(copy) << copy.error;
    EXPECT_EQ(copy.value.steps, project.steps);
    EXPECT_EQ(copy.value.title, "Stand");
    EXPECT_TRUE(copy.value.removedMedia.empty()) << "Only undo needs these";
    const auto parts = PartsOf(copy.value.model);
    const auto own = PartsOf(project.model);
    ASSERT_EQ(parts.size(), 2U);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        EXPECT_EQ(parts[i]->id, own[i]->id);
        EXPECT_NE(parts[i]->shape, own[i]->shape);
        EXPECT_NEAR(test::BoundsOf(parts[i]->shape).max.z, test::BoundsOf(own[i]->shape).max.z, 1e-6);
    }
}

TEST(ProjectCopier, OnlyChangedShapesAreCopiedAgain) {
    auto project = Stand();
    ProjectCopier copier;
    const auto first = copier.Copy(project);
    project.model.roots[0].shape = test::Box(50, 50, 8);
    const auto second = copier.Copy(project);
    ASSERT_TRUE(first && second);
    EXPECT_NE(first.value.model.roots[0].shape, second.value.model.roots[0].shape);
    EXPECT_NEAR(test::BoundsOf(second.value.model.roots[0].shape).max.z, 8.0, 1e-6);
    EXPECT_EQ(first.value.model.roots[1].children[0].shape, second.value.model.roots[1].children[0].shape);
}

TEST(ProjectCopier, TheCopyCanBeSaved) {
    const test::TestFolder folder;
    ProjectCopier copier;
    const auto copy = copier.Copy(Stand());
    ASSERT_TRUE(copy) << copy.error;
    ASSERT_TRUE(core::SaveProject(copy.value, folder / "copy.winst"));
    const auto read = core::LoadProject(folder / "copy.winst");
    ASSERT_TRUE(read) << read.error;
    EXPECT_EQ(read.value.steps, copy.value.steps);
    EXPECT_EQ(PartsOf(read.value.model).size(), 2U);
}

} // namespace
