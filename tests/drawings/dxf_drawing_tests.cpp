#include "instructor/drawings/dxf_drawing.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

#include <fstream>

namespace {

using instructor::drawings::ReadDxf;
using instructor::test::TestFolder;

constexpr const char* kEnd = "0\nENDSEC\n0\nEOF\n";
constexpr const char* kStart = "0\nSECTION\n2\nENTITIES\n";

std::filesystem::path Write(const std::filesystem::path& file, const std::string& entities) {
    std::ofstream(file, std::ios::binary) << kStart << entities << kEnd;
    return file;
}

TEST(DxfDrawing, BecomesAPictureWithUpAtTheTop) {
    const TestFolder folder;
    const auto file = Write(folder / "part.dxf", "0\nLINE\n8\n0\n10\n0\n20\n0\n11\n100\n21\n0\n0\nLINE\n8\n0\n10\n100\n20\n0\n11\n100\n21\n50\n"
                                                 "0\nCIRCLE\n8\n0\n10\n50\n20\n25\n40\n10\n0\nTEXT\n8\n0\n10\n5\n20\n5\n40\n3\n1\nM6\n");
    const auto drawing = ReadDxf(file);
    ASSERT_TRUE(drawing) << drawing.error;
    EXPECT_EQ(drawing.value.leftOut, 1) << "The text";
    const auto& svg = drawing.value.svg;
    EXPECT_NE(svg.find(R"(viewBox="0 0 4160.00 2160.00")"), std::string::npos) << svg.substr(0, 300);
    EXPECT_NE(svg.find("80.00,2080.00 4080.00,2080.00"), std::string::npos) << "The lower line is at the bottom";
    EXPECT_NE(svg.find("4080.00,2080.00 4080.00,80.00"), std::string::npos);
}

TEST(DxfDrawing, SaysWhatIsWrong) {
    const TestFolder folder;
    EXPECT_FALSE(ReadDxf(folder / "none.dxf"));
    EXPECT_FALSE(ReadDxf(Write(folder / "empty.dxf", "")));
}

} // namespace
