#include "instructor/core/needed.hpp"

#include <gtest/gtest.h>

namespace {

using instructor::core::Fastener;
using instructor::core::Step;
using instructor::core::Tool;

TEST(Needed, AddsFastenersAndUsesToolsAgain) {
    std::vector<Step> steps(2);
    steps[0].tools = {{"Torque wrench", "10 Nm", 1, {}}, {"Clamp", "", 1, {}}};
    steps[1].tools = {{"Clamp", "", 2, {}}, {"Torque wrench", "25 Nm", 1, {}}};
    steps[0].fasteners = {{"Screw", "M6", "10 Nm", 2}};
    steps[1].fasteners = {{"Screw", "M6", "10 Nm", 4}, {"Screw", "M8", "25 Nm", 1}};
    const auto all = NeededFor(steps);
    EXPECT_EQ(all.tools, (std::vector<Tool>{{"Torque wrench", "10 Nm", 1, {}}, {"Clamp", "", 2, {}}, {"Torque wrench", "25 Nm", 1, {}}}));
    EXPECT_EQ(all.fasteners, (std::vector<Fastener>{{"Screw", "M6", "10 Nm", 6}, {"Screw", "M8", "25 Nm", 1}}));
}

} // namespace
