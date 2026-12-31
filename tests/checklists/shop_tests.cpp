#include "instructor/checklists/shop.hpp"
#include "instructor/checklists/standard.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace {

using namespace instructor::checklists;
using instructor::core::Checklist;
using instructor::core::When;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

class ShopFolder : public ::testing::Test {
protected:
    ShopFolder() : folder_(fs::temp_directory_path() / (std::string("instructor_shop_") + ::testing::UnitTest::GetInstance()->current_test_info()->name())) {
        fs::remove_all(folder_);
        fs::create_directories(shop_);
    }
    ~ShopFolder() override {
        std::error_code ignored;
        fs::remove_all(folder_, ignored);
    }

    static Checklist Ours(const std::string& station = {}) {
        auto checklist = CopyOf(StandardChecklists().front(), "ours", "Ours");
        if (!station.empty()) {
            checklist.stations = {station};
        }
        return checklist;
    }

    fs::path folder_;
    fs::path shop_ = folder_ / "shop";
    fs::path device_ = folder_ / "device";
};

TEST_F(ShopFolder, IsThereWithoutTheNetworkToo) {
    GageList gages;
    gages.gages = {{"CAL-14", "Caliper", 2099y / 4 / 30, true}};
    ASSERT_TRUE(SaveGages(gages, shop_));
    ASSERT_TRUE(SaveChecklist(Ours(), shop_));
    const auto online = ReadShop(shop_, device_);
    EXPECT_FALSE(online.isCopy);
    EXPECT_TRUE(online.problems.empty()) << online.problems.front();

    fs::rename(shop_, folder_ / "away");
    const auto offline = ReadShop(shop_, device_);
    EXPECT_TRUE(offline.isCopy);
    EXPECT_EQ(offline.problems.size(), 1U);
    EXPECT_EQ(offline.checklists, online.checklists);
    EXPECT_EQ(offline.gages.gages, gages.gages);
    EXPECT_EQ(offline.gages.changed, online.gages.changed);

    fs::remove_all(device_);
    EXPECT_EQ(ReadShop(shop_, device_).gages.state, ListState::Missing) << "Without any list, no gage counts as good";
}

TEST_F(ShopFolder, WithADamagedListTrustsNoGage) {
    std::ofstream(shop_ / "gages.csv") << "id,due\nCAL-14,soon";
    const auto shop = ReadShop(shop_, device_);
    EXPECT_EQ(shop.gages.state, ListState::Missing);
    ASSERT_EQ(shop.problems.size(), 1U);
    EXPECT_NE(shop.problems[0].find("CAL-14"), std::string::npos);
    fs::remove(shop_ / "gages.csv");
    EXPECT_EQ(ReadShop(shop_, device_).gages.state, ListState::None) << "The shop keeps none";
}

TEST_F(ShopFolder, HasStandardChecklistsUntilItHasItsOwn) {
    Shop shop;
    ASSERT_EQ(ChecklistsFor(shop, When::ShiftStart, "a").size(), 1U);
    EXPECT_EQ(ChecklistsFor(shop, When::ShiftStart, "a")[0].id, "standard-shift-start");
    shop.checklists = {Ours("a")};
    EXPECT_EQ(ChecklistsFor(shop, When::ShiftStart, "a")[0].id, "ours");
    EXPECT_EQ(ChecklistsFor(shop, When::ShiftStart, "b")[0].id, "standard-shift-start");
}

TEST_F(ShopFolder, TakesOnlySafeNames) {
    auto checklist = Ours();
    checklist.id = "../outside";
    EXPECT_FALSE(SaveChecklist(checklist, shop_));
}

TEST_F(ShopFolder, GetsOnlyWhatHasChanged) {
    const auto empty = ReadShop(shop_, device_);
    auto first = empty;
    first.checklists = {Ours()};
    first.gages.gages = {{"CAL-14", "Caliper", 2099y / 4 / 30, true}};
    const auto saved = SaveChanges(empty, first, shop_);
    ASSERT_TRUE(saved) << saved.error;
    const auto before = ReadShop(shop_, device_);
    EXPECT_EQ(before.checklists, first.checklists);
    EXPECT_EQ(before.gages.gages, first.gages.gages);

    auto mine = before, theirs = before;
    mine.checklists[0].title = "Mine";
    theirs.checklists[0].title = "Theirs";
    ASSERT_TRUE(SaveChanges(before, theirs, shop_));
    EXPECT_FALSE(SaveChanges(before, mine, shop_)) << "It would undo the work of someone else";
    EXPECT_EQ(ReadShop(shop_, device_).checklists.at(0).title, "Theirs");
    auto gages = before;
    gages.gages.gages.clear();
    EXPECT_TRUE(SaveChanges(before, gages, shop_)) << "Nobody else has changed the gages";
    EXPECT_EQ(ReadShop(shop_, device_).gages.state, ListState::None);
    EXPECT_TRUE(SaveChanges(ReadShop(shop_, device_), empty, shop_));
    EXPECT_TRUE(ReadShop(shop_, device_).checklists.empty());

    fs::rename(shop_, folder_ / "away");
    EXPECT_FALSE(SaveChanges(empty, first, shop_)) << "The folder must not appear in a wrong place";
}

TEST_F(ShopFolder, KeepsTheOtherColumnsOfAGageList) {
    std::ofstream(shop_ / "gages.csv") << "ID,Name,Due,Location\nCAL-14,Caliper,2099-04-30,Room 2\n";
    const auto before = ReadShop(shop_, device_);
    ASSERT_EQ(before.gages.gages.size(), 1U);
    auto after = before;
    after.gages.gages[0].name = "Other";
    EXPECT_FALSE(SaveChanges(before, after, shop_));
    EXPECT_EQ(ReadShop(shop_, device_).gages.gages, before.gages.gages);
}

} // namespace
