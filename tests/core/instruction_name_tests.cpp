#include "instructor/core/instruction_name.hpp"
#include "instructor/core/model_changes.hpp"

#include <gtest/gtest.h>

namespace {

using namespace instructor::core;

Project FromTheModel() {
    Project project;
    project.model.name = "Assembly1";
    project.title = "Assembly1"; // As a program does that opens a model
    return project;
}

TEST(InstructionName, IsTheFileUntilSomebodyChoosesATitle) {
    auto project = FromTheModel();
    EXPECT_EQ(NameOf(project, {}), "Assembly1") << "There is nothing better yet";
    EXPECT_EQ(NameOf(project, "folder/Drone guide v1.2.winst"), "Drone guide v1.2");
    const std::u8string umlaut = u8"Schl\u00fcssel";
    EXPECT_EQ(NameOf(project, std::filesystem::path(umlaut + u8".winst")), std::string(umlaut.begin(), umlaut.end()));
    project.title = "Mount the motor";
    EXPECT_EQ(NameOf(project, "Drone guide.winst"), "Mount the motor");
    project.title.clear();
    EXPECT_EQ(NameOf(project, "Drone guide.winst"), "Drone guide");
}

TEST(InstructionName, AModelWithAnotherNameIsNoChosenTitle) {
    auto project = FromTheModel();
    Model renamed;
    renamed.name = "Assembly2";
    TakeOverModel(project, renamed);
    EXPECT_EQ(NameOf(project, "Drone guide.winst"), "Drone guide");
    project.title = "Mount the motor";
    TakeOverModel(project, FromTheModel().model);
    EXPECT_EQ(project.title, "Mount the motor");
}

TEST(InstructionName, NotesOfOperatorsAreFoundByTitleAndModel) {
    auto project = FromTheModel();
    project.title = "Mount the motor";
    EXPECT_TRUE(IsNamed(project, "Mount the motor"));
    EXPECT_TRUE(IsNamed(project, "Assembly1")) << "Notes from before somebody chose the title";
    EXPECT_FALSE(IsNamed(project, "Another one"));
}

} // namespace
