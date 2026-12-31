#include "instructor/cad/open_model.hpp"

#include "test_files.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using instructor::cad::OpenModel;
using instructor::test::BoundsOf;
using instructor::test::TestFolder;
namespace fs = std::filesystem;

const fs::path kFiles = INSTRUCTOR_TEST_FILES; // What the files hold is in the README there.

std::vector<std::string> NamesOf(const instructor::core::Model& model) {
    std::vector<std::string> names;
    for (const auto* part : PartsOf(model)) {
        names.push_back(part->name);
    }
    return names;
}

TEST(NativeFile, OpensAnAlibrePartInItsSize) {
    const auto opened = OpenModel(kFiles / "asm_box.AD_PRT");
    ASSERT_TRUE(opened) << opened.error;
    EXPECT_EQ(NamesOf(opened.value), std::vector<std::string>{"asm_box"});
    EXPECT_TRUE(opened.value.warnings.empty());
    const auto bounds = BoundsOf(PartsOf(opened.value)[0]->shape);
    EXPECT_NEAR(bounds.min.x, -10.0, 1e-3);
    EXPECT_NEAR(bounds.max.y, 15.0, 1e-3);
    EXPECT_NEAR(bounds.max.z, 10.0, 1e-3);
}

TEST(NativeFile, OpensAnAlibreAssemblyWithItsParts) {
    const auto opened = OpenModel(kFiles / "asm_two.AD_ASM");
    ASSERT_TRUE(opened) << opened.error;
    EXPECT_EQ(opened.value.name, "asm_two");
    EXPECT_TRUE(opened.value.warnings.empty());
    const auto parts = PartsOf(opened.value);
    ASSERT_EQ(NamesOf(opened.value), (std::vector<std::string>{"asm_box", "asm_cylinder"}));
    EXPECT_NEAR(BoundsOf(parts[1]->shape).min.x, 30.0, 1e-3);
    EXPECT_NEAR(BoundsOf(parts[1]->shape).max.z, 15.0, 1e-3);
}

TEST(NativeFile, KeepsTheTreeOfAnAlibreAssembly) {
    const auto opened = OpenModel(kFiles / "asm_nested.AD_ASM");
    ASSERT_TRUE(opened) << opened.error;
    const auto* box = FindNode(opened.value, "asm_nested/asm_two/asm_box");
    ASSERT_NE(box, nullptr);
    EXPECT_NEAR(BoundsOf(box->shape).min.z, 50.0, 1e-3);
    EXPECT_EQ(PartsOf(opened.value).size(), 3U);
}

TEST(NativeFile, PutsRepeatedPartsInTheirPlaces) {
    const auto opened = OpenModel(kFiles / "asm_repeat.AD_ASM");
    ASSERT_TRUE(opened) << opened.error;
    const auto names = NamesOf(opened.value);
    EXPECT_EQ(std::count(names.begin(), names.end(), "asm_box"), 2) << ::testing::PrintToString(names);
    const auto parts = PartsOf(opened.value);
    EXPECT_TRUE(std::any_of(parts.begin(), parts.end(), [](const auto* part) {
        const auto bounds = BoundsOf(part->shape);
        return part->name == "asm_box" && std::abs(bounds.min.y - 25.0) < 1e-3 && std::abs(bounds.min.z - 10.0) < 1e-3;
    })) << "The second box is moved by 40 in Y and 10 in Z";
    EXPECT_TRUE(std::none_of(parts.begin(), parts.end(), [](const auto* part) { return BoundsOf(part->shape).min.y < -45.0; }))
        << "The suppressed cylinder is not part of the model";
}

TEST(NativeFile, OpensAnInventorPart) {
    const auto opened = OpenModel(kFiles / "INV_nist_ctc_01_asme1_2021.ipt");
    ASSERT_TRUE(opened) << opened.error;
    ASSERT_EQ(PartsOf(opened.value).size(), 1U);
    const auto bounds = BoundsOf(PartsOf(opened.value)[0]->shape);
    std::vector<double> size{bounds.SizeX(), bounds.SizeY(), bounds.SizeZ()};
    std::sort(size.begin(), size.end());
    EXPECT_NEAR(size[0], 150.0, 1e-3) << "It is in millimeters";
    EXPECT_NEAR(size[1], 450.0, 1e-3);
    EXPECT_NEAR(size[2], 800.0, 1e-3);
}

TEST(NativeFile, NamesTheMissingParts) {
    const TestFolder folder;
    fs::copy_file(kFiles / "asm_two.AD_ASM", folder / "asm_two.AD_ASM");
    const auto nothing = OpenModel(folder / "asm_two.AD_ASM");
    ASSERT_FALSE(nothing);
    EXPECT_NE(nothing.error.find("asm_box, asm_cylinder"), std::string::npos) << nothing.error;

    fs::copy_file(kFiles / "asm_box.AD_PRT", folder / "asm_box.AD_PRT");
    const auto half = OpenModel(folder / "asm_two.AD_ASM");
    ASSERT_TRUE(half) << half.error;
    EXPECT_EQ(NamesOf(half.value), std::vector<std::string>{"asm_box"});
    ASSERT_EQ(half.value.warnings.size(), 1U);
    EXPECT_NE(half.value.warnings[0].find("not found: asm_cylinder."), std::string::npos) << half.value.warnings[0];
    EXPECT_EQ(half.value.notShown, std::vector<std::string>{"asm_cylinder"}) << "Operators have to know it too";
}

TEST(NativeFile, OpensFilesWithOtherLettersInTheName) {
    const TestFolder folder;
    const fs::path file = (folder / "part").replace_filename(u8"Tür 中 & Co.AD_PRT");
    fs::copy_file(kFiles / "box_hole.AD_PRT", file);
    const auto opened = OpenModel(file);
    ASSERT_TRUE(opened) << opened.error;
    EXPECT_EQ(PartsOf(opened.value).size(), 1U);
}

TEST(NativeFile, SaysWhatToDoWithFilesItCannotRead) {
    const TestFolder folder;
    std::ofstream(folder / "broken.ipt") << "This is not a model";
    std::ofstream(folder / "machine.iam") << "Assemblies of Inventor are not read yet";
    for (const char* name : {"broken.ipt", "machine.iam"}) {
        const auto opened = OpenModel(folder / name);
        ASSERT_FALSE(opened);
        EXPECT_NE(opened.error.find(name), std::string::npos) << opened.error;
        EXPECT_NE(opened.error.find("STEP"), std::string::npos) << opened.error;
    }
}

} // namespace