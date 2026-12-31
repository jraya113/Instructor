#include "instructor/spark/spark_model.hpp"
#include "spark_files.hpp"

#include <gtest/gtest.h>

namespace {

using namespace instructor::test;
using instructor::spark::ModelsIn;
using instructor::spark::ReadSparkProject;

/// A file as the operator test had it: its main document is a layout, and the product is an assembly behind it.
void SaveLayoutAndAssembly(const std::filesystem::path& file) {
    Save(file, package::Kind::Part, {DocumentEntry(DocumentWith({Imported("Sketch block", "body_1", Box(9, 9, 9))}))});
    Save(package::AddressOf({file, "parts/Shaft"}), package::Kind::Part, PartWithFinishedBody());
    const auto unit = DocumentWith({Component("Shaft:1", "body_1", "#parts/Shaft", {}), Component("Shaft:2", "body_2", "#parts/Shaft", {50, 0, 0})});
    Save(package::AddressOf({file, "parts/Unit"}), package::Kind::Assembly, {DocumentEntry(unit)});
    const auto whole = DocumentWith({Component("Unit:1", "body_1", "#parts/Unit", {}), Component("Shaft:1", "body_2", "#parts/Shaft", {0, 80, 0})});
    Save(package::AddressOf({file, "parts/Whole"}), package::Kind::Assembly, {DocumentEntry(whole)});
}

TEST(ModelsInFile, TheAssemblyComesBeforeTheLayout) {
    const TestFolder folder;
    SaveLayoutAndAssembly(folder / "Stand.SPARK");
    const auto models = ModelsIn(folder / "Stand.SPARK");
    ASSERT_EQ(models.size(), 2U) << "The unit is in the whole one, and the shaft is only a part";
    EXPECT_EQ(models[0].document, "parts/Whole");
    EXPECT_EQ(models[0].name, "Whole");
    EXPECT_TRUE(models[0].isAssembly);
    EXPECT_EQ(models[1].document, "");
    EXPECT_EQ(models[1].name, "Stand");
    EXPECT_FALSE(models[1].isAssembly);
}

TEST(ModelsInFile, TheOneThatWasAskedForOpens) {
    const TestFolder folder;
    SaveLayoutAndAssembly(folder / "Stand.SPARK");
    const json presentation{{"format", "SPARK3D presentation"}, {"version", 2}, {"model", "#parts/Whole"}, {"shown", 1},
                            {"views", json::array({{{"id", 1}, {"steps", json::array({{{"title", "Take the unit"}, {"bodies", json::array({"body_1"})}}})}}})}};
    Save(package::AddressOf({folder / "Stand.SPARK", "presentations/Show"}), package::Kind::Presentation,
         {{std::string(package::kPresentationEntry), presentation.dump(), 2}});

    const auto whole = ReadSparkProject(folder / "Stand.SPARK", "parts/Whole");
    ASSERT_TRUE(whole) << whole.error;
    EXPECT_EQ(whole.value.title, "Stand - Whole");
    EXPECT_EQ(PartsOf(whole.value.model).size(), 3U);
    ASSERT_EQ(whole.value.steps.size(), 1U) << "Its presentation is in the same file";
    const auto layout = ReadSparkProject(folder / "Stand.SPARK");
    ASSERT_TRUE(layout) << layout.error;
    EXPECT_EQ(layout.value.title, "Stand");
    EXPECT_EQ(PartsOf(layout.value.model).size(), 1U);
    EXPECT_TRUE(layout.value.steps.empty());
    const auto gone = ReadSparkProject(folder / "Stand.SPARK", "parts/Gone");
    ASSERT_FALSE(gone);
    EXPECT_EQ(gone.error, "The file Stand.SPARK has no Gone in it.");
}

TEST(ModelsInFile, ThereIsNothingToChooseInMostFiles) {
    const TestFolder folder;
    const auto file = folder / "Stand.SPARK";
    Save(file, package::Kind::Assembly, {DocumentEntry(DocumentWith({Component("Unit:1", "body_1", "#parts/Unit", {})}))});
    Save(package::AddressOf({file, "parts/Unit"}), package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Imported("Housing", "body_1", Box(9, 9, 9))}))});
    Save(package::AddressOf({file, "parts/Shaft"}), package::Kind::Part, PartWithFinishedBody());
    EXPECT_EQ(ModelsIn(file).size(), 1U);
    EXPECT_TRUE(ModelsIn(folder / "None.SPARK").empty());
}

} // namespace
