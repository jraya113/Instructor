#include "instructor/cad/open_model.hpp"
#include "instructor/core/project_file.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>

// The files in samples/ come from tools/make_sample.cpp.
namespace {

using namespace instructor::core;

const std::filesystem::path kSamples(INSTRUCTOR_SAMPLES);

TEST(Sample, StepFileHasTheNamedParts) {
    const auto model = instructor::cad::OpenModel(kSamples / "shaft_support.step");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(PartsOf(model.value).size(), 5U);
    EXPECT_TRUE(model.value.warnings.empty());
    EXPECT_NE(FindNode(model.value, "Shaft support/Screws/Screw left"), nullptr);
}

TEST(Sample, ProjectBuildsTheWholeAssembly) {
    const auto project = LoadProject(kSamples / "shaft_support.winst");
    ASSERT_TRUE(project) << project.error;
    const auto& steps = project.value.steps;
    ASSERT_EQ(steps.size(), 4U);
    EXPECT_EQ(project.value.PartsStillMissing(0).size(), 4U);
    EXPECT_TRUE(project.value.PartsStillMissing(3).empty());
    for (const auto& step : steps) {
        for (const auto& id : step.parts) {
            EXPECT_NE(FindNode(project.value.model, id), nullptr) << id;
        }
    }
    EXPECT_TRUE(std::any_of(steps.begin(), steps.end(), [](const auto& step) { return !step.tools.empty(); }));
}

} // namespace
