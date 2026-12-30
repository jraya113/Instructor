#include "instructor/core/fasteners.hpp"
#include "test_files.hpp"

namespace {

using namespace instructor::core;
using instructor::test::Box;

TEST(Fasteners, AreKnownByTheirNames) {
    for (const char* name : {"4-40x0.375_SHCS REV 2:1", "Hex head screw ISO 4017 M8 x 30", "4-40_Hex_Nut:3", "Washer<2>", "M6 bolts", "7-3_Stud REV 2:1"}) {
        EXPECT_TRUE(IsFastenerName(name)) << name;
    }
    for (const char* name : {"Bearing block", "Nutrient tank", "Boltless frame", "6-1_Cylinder_Head", ""}) {
        EXPECT_FALSE(IsFastenerName(name)) << name;
    }
}

TEST(Fasteners, EqualOnesAreCounted) {
    Model model;
    for (const char* name : {"Plate", "Hex head screw ISO 4017 M8 x 30:1", "Hex head screw ISO 4017 M8 x 30:2", "4-40x0.375_SHCS:1", "Washer:1",
                             "Socket head cap screw ASME B18.3 #4-40 UNC x 1-1/4 in:1"}) {
        model.roots.push_back({"", name, Box(1, 1, 1), std::nullopt, {}});
    }
    AssignIdsFromNames(model);
    Step step;
    for (const auto& root : model.roots) {
        step.parts.push_back(root.id);
    }
    EXPECT_EQ(FastenersIn(model, step), (std::vector<Fastener>{{"Hex head screw ISO 4017", "M8 x 30", "", 2},
                                                              {"SHCS", "4-40x0.375", "", 1},
                                                              {"Washer", "", "", 1},
                                                              {"Socket head cap screw ASME B18.3", "#4-40 UNC x 1-1/4 in", "", 1}}));
    step.parts = {model.roots[0].id};
    EXPECT_TRUE(FastenersIn(model, step).empty()) << "Only those that the step adds";
}

} // namespace
