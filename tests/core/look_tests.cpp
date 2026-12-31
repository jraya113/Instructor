#include "instructor/core/look.hpp"

#include <gtest/gtest.h>

namespace {

using namespace instructor::core;

TEST(Look, KnowsHowWellColorsCanBeRead) {
    EXPECT_NEAR(Contrast("#000000", "#ffffff"), 21.0, 0.01);
    EXPECT_NEAR(Contrast("#ffffff", "#000000"), 21.0, 0.01);
    EXPECT_NEAR(Contrast("#777777", "#FFFFFF"), 4.48, 0.01);
    EXPECT_DOUBLE_EQ(Contrast("#1f6fe5", "#1f6fe5"), 1.0);
}

TEST(Look, ReadyLooksAreEasyToRead) {
    for (const auto& ready : kReadyLooks) {
        const Look look = WithColorsOf(ready, {"Arial", 120, "#ff0000", "", "", ""});
        EXPECT_EQ(look.font, "Arial");
        EXPECT_EQ(look.textPercent, 120);
        EXPECT_EQ(look, Cleaned(look)) << ready.name;
        EXPECT_TRUE(ProblemsOf(look).empty()) << ready.name << ": " << ProblemsOf(look).front();
        const auto colors = ColorsOf(look);
        EXPECT_GE(Contrast(colors.quiet, colors.panel), 4.5) << ready.name;
        EXPECT_GE(Contrast(colors.quiet, colors.page), 4.5) << ready.name;
        EXPECT_GE(Contrast(colors.accentInk, colors.accent), 4.0) << ready.name;
        EXPECT_GE(Contrast(colors.accentInk, colors.accentPressed), 4.0) << ready.name;
    }
}

TEST(Look, SaysWhatIsHardToRead) {
    Look look;
    look.text = "#e0e0e0";
    EXPECT_EQ(ProblemsOf(look).size(), 2U) << "On the panels and on the page";
    look = {};
    look.main = "#f0f0f0";
    EXPECT_EQ(ProblemsOf(look).size(), 1U);
    EXPECT_EQ(ColorsOf(look).accentInk, "#000000") << "White cannot be read on it";
    EXPECT_EQ(ColorsOf(look).emphasis, ColorsOf(look).ink);
}

TEST(Look, PaperStaysReadable) {
    EXPECT_EQ(PaperColorsOf({}).title, kNoteInk);
    Look look;
    look.main = "#1f7a43";
    look.text = "#202020";
    EXPECT_EQ(PaperColorsOf(look).ink, "#202020");
    EXPECT_EQ(PaperColorsOf(look).title, "#1f7a43");
    look.main = "#ffd400"; // Yellow and white, for a black screen
    look.text = "#ffffff";
    EXPECT_EQ(PaperColorsOf(look).ink, kNoteInk);
    EXPECT_EQ(PaperColorsOf(look).title, kNoteInk);
}

TEST(Look, LeavesOutWhatNobodyCanShow) {
    const Look clean = Cleaned({"Arial", 900, "red", "#12345", "#12345g", "#ABCDEF"});
    EXPECT_EQ(clean, (Look{"Arial", kMostTextPercent, "", "", "", "#ABCDEF"}));
}

TEST(Look, WarningsStandOut) {
    EXPECT_GE(Contrast(kWarningStrong, kWarningColor), 4.5);
    EXPECT_GE(Contrast(kCautionStrong, kCautionColor), 4.5);
}

} // namespace
