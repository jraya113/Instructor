#include "instructor/core/model.hpp"

#include <gtest/gtest.h>

namespace {

using instructor::core::Model;
using instructor::core::Node;

Node Named(const std::string& name, std::vector<Node> children = {}) {
    Node node;
    node.name = name;
    node.children = std::move(children);
    return node;
}

TEST(Model, IdsArePathsOfNames) {
    Model model;
    model.roots = {Named("Pump", {Named("Shaft"), Named("Screw"), Named("Screw")})};
    AssignIdsFromNames(model);
    EXPECT_EQ(model.roots[0].id, "Pump");
    EXPECT_EQ(model.roots[0].children[0].id, "Pump/Shaft");
    EXPECT_EQ(model.roots[0].children[1].id, "Pump/Screw");
    EXPECT_EQ(model.roots[0].children[2].id, "Pump/Screw#2");
}

TEST(Model, IdsStayUniqueForAwkwardNames) {
    Model model;
    model.roots = {Named("a"), Named("a"), Named("a#2"), Named(""), Named("x/y")};
    AssignIdsFromNames(model);
    EXPECT_EQ(model.roots[1].id, "a#2");
    EXPECT_EQ(model.roots[2].id, "a#2#2");
    EXPECT_EQ(model.roots[3].id, "Part");
    EXPECT_EQ(model.roots[4].id, "x_y");
}

TEST(Model, FindsNodesAtEveryLevel) {
    Model model;
    model.roots = {Named("Pump", {Named("Shaft")})};
    AssignIdsFromNames(model);
    ASSERT_NE(FindNode(model, "Pump/Shaft"), nullptr);
    EXPECT_EQ(FindNode(model, "Pump/Shaft")->name, "Shaft");
    EXPECT_EQ(FindNode(model, "Shaft"), nullptr);
    EXPECT_TRUE(PartsOf(model).empty()) << "Nothing here has a shape";
}

} // namespace
