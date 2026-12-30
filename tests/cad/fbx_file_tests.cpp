#include "instructor/cad/open_model.hpp"

#include "test_files.hpp"

#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

using instructor::cad::OpenModel;
using instructor::test::BoundsOf;
using instructor::test::TestFolder;
namespace fs = std::filesystem;

/// An FBX file as text with a red wedge that reaches 1 in X, 2 in Y and 3 in Z. It has Y up and centimeters.
std::string Wedge(const TestFolder& folder) {
    std::ofstream(folder / "wedge.mtl") << "newmtl red\nKd 1 0 0\n";
    std::ofstream(folder / "wedge.obj") << "mtllib wedge.mtl\no Wedge\nusemtl red\nv 0 0 0\nv 1 0 0\nv 0 2 0\nv 0 0 3\n"
                                           "f 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n";
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile((folder / "wedge.obj").string(), 0);
    EXPECT_NE(scene, nullptr) << importer.GetErrorString();
    Assimp::Exporter exporter;
    EXPECT_EQ(exporter.Export(scene, "fbxa", (folder / "wedge.fbx").string()), aiReturn_SUCCESS) << exporter.GetErrorString();
    std::ifstream file(folder / "wedge.fbx", std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

/// Changes a number in the header of the file.
void Set(std::string& text, const std::string& name, const std::string& value) {
    const auto at = text.find("\"" + name + "\"");
    ASSERT_NE(at, std::string::npos) << name;
    const auto end = text.find('\n', at);
    const auto start = text.rfind(',', end) + 1;
    text.replace(start, end - start, value);
}

TEST(FbxFile, OpensWithNameColorAndSize) {
    const TestFolder folder;
    Wedge(folder);
    const auto opened = OpenModel(folder / "wedge.fbx");
    ASSERT_TRUE(opened) << opened.error;
    const auto parts = PartsOf(opened.value);
    ASSERT_EQ(parts.size(), 1U);
    EXPECT_EQ(parts[0]->name, "Wedge");
    ASSERT_TRUE(parts[0]->color);
    EXPECT_NEAR(parts[0]->color->r, 1.0, 0.01);
    EXPECT_NEAR(parts[0]->color->g, 0.0, 0.01);
    const auto bounds = BoundsOf(parts[0]->shape);
    EXPECT_NEAR(bounds.max.x, 10.0, 1e-3) << "Centimeters";
    EXPECT_NEAR(bounds.max.z, 20.0, 1e-3) << "Y was up";
    EXPECT_NEAR(bounds.min.y, -30.0, 1e-3);
}

TEST(FbxFile, KnowsOtherUnitsAndAxes) {
    const TestFolder folder;
    auto text = Wedge(folder);
    Set(text, "UpAxis", "2"); // Z, as in CAD programs
    Set(text, "FrontAxis", "1");
    Set(text, "FrontAxisSign", "-1");
    Set(text, "UnitScaleFactor", "0.1"); // Millimeters
    const fs::path file = (folder / "x").replace_filename(u8"Käfig.FBX");
    std::ofstream(file, std::ios::binary) << text;
    const auto opened = OpenModel(file);
    ASSERT_TRUE(opened) << opened.error;
    const auto bounds = BoundsOf(PartsOf(opened.value)[0]->shape);
    EXPECT_NEAR(bounds.max.x, 1.0, 1e-3);
    EXPECT_NEAR(bounds.max.y, 2.0, 1e-3);
    EXPECT_NEAR(bounds.max.z, 3.0, 1e-3);
    EXPECT_NEAR(bounds.min.y, 0.0, 1e-3);
}

TEST(FbxFile, SaysWhenItIsDamaged) {
    const TestFolder folder;
    std::ofstream(folder / "broken.fbx") << "This is not a model";
    const auto opened = OpenModel(folder / "broken.fbx");
    ASSERT_FALSE(opened);
    EXPECT_NE(opened.error.find("broken.fbx"), std::string::npos) << opened.error;
}

} // namespace
