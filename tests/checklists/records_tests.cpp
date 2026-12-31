#include "instructor/checklists/records.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace {

using namespace instructor::checklists;
using instructor::core::AnswerKind;
using instructor::core::Checklist;
using namespace std::chrono_literals;
using std::chrono::sys_days;
namespace fs = std::filesystem;

const Moment kNow{sys_days{2027y / 1 / 1} + 2h, -5h}; // Still December in New York

class Records : public ::testing::Test {
protected:
    Records() : folder_(fs::temp_directory_path() / (std::string("instructor_records_") + ::testing::UnitTest::GetInstance()->current_test_info()->name())) {
        fs::remove_all(folder_);
        fs::create_directories(folder_);
    }
    ~Records() override {
        std::error_code ignored;
        fs::remove_all(folder_, ignored);
    }

    static instructor::checklists::Run Filled() {
        Checklist checklist;
        checklist.id = "final";
        checklist.title = "Final inspection";
        auto& length = checklist.Add({});
        length.text = "Length";
        length.kind = AnswerKind::Measure;
        length.min = -1.0;
        length.max = 1.0;
        length.unit = "mm";
        length.gage = "PG-21";
        checklist.Add({}).text = "No scratches";
        GageList gages;
        gages.state = ListState::Read;
        gages.gages = {{"PG-21", "", 2026y / 1 / 1, true}, {"PG-22", "", 2028y / 1 / 1, true}};
        instructor::checklists::Run run(checklist, gages, kNow.Today()); // GoogleTest has a Run too.
        run.UseGage("q1", "PG-22");
        run.SetValue("q1", "-0.5");
        run.SetValue("q2", std::string(kNotOk));
        run.Release("q2", "Lee", "=Agreed, \"as is\"");
        return run;
    }
    static Record Finished(Moment when = kNow) {
        const auto record = Finish(Filled(), {"Sam", "Station 2/ö", "Shaft support", "0042", "", ""}, when);
        EXPECT_TRUE(record) << record.error;
        return record.value;
    }

    fs::path folder_;
};

TEST_F(Records, NeedAllAnswersAndAName) {
    auto run = Filled();
    EXPECT_EQ(Finish(run, {" "}, kNow).error, "Enter your name first.");
    run.SetValue("q1", "");
    EXPECT_EQ(Finish(run, {"Sam"}, kNow).error, "One question is still open.");
}

TEST_F(Records, KeepEverything) {
    const auto record = Finished();
    EXPECT_EQ(record.lines[0].gage, "PG-22");
    EXPECT_EQ(record.lines[1].judgement.verdict, Verdict::Released);
    const auto saved = SaveRecord(record, folder_);
    ASSERT_TRUE(saved) << saved.error;
    EXPECT_EQ(saved.value.parent_path().filename(), "2026-12");
    const auto found = ReadRecords(folder_);
    EXPECT_TRUE(found.problems.empty());
    ASSERT_EQ(found.records.size(), 1U);
    EXPECT_EQ(found.records[0], record);
}

TEST_F(Records, AreNeverReplaced) {
    auto record = Finished();
    ASSERT_TRUE(SaveRecord(record, folder_));
    record.circumstances.name = "Someone else";
    EXPECT_FALSE(SaveRecord(record, folder_));
    EXPECT_EQ(ReadRecords(folder_).records.at(0).circumstances.name, "Sam");
    record.id = "../outside";
    EXPECT_FALSE(SaveRecord(record, folder_));
}

TEST_F(Records, AreFoundBesideDamagedOnes) {
    auto later = kNow;
    later.utc += 24h;
    ASSERT_TRUE(SaveRecord(Finished(), folder_));
    ASSERT_TRUE(SaveRecord(Finished(later), folder_));
    std::ofstream(folder_ / "half.json") << "{\"format\": \"Instruc";
    const auto found = ReadRecords(folder_);
    ASSERT_EQ(found.records.size(), 2U);
    EXPECT_EQ(found.records[0].finished, later);
    ASSERT_EQ(found.problems.size(), 1U);
    EXPECT_TRUE(found.problems[0].starts_with("half.json"));
    EXPECT_TRUE(ReadRecords(folder_ / "none").problems.empty());
}

TEST_F(Records, GoToTheShopWhenTheNetworkIsBack) {
    const auto device = folder_ / "device", shop = folder_ / "shop";
    const auto first = Finished();
    ASSERT_TRUE(SaveRecord(first, device));
    ASSERT_TRUE(SaveRecord(Finished(), device));
    ASSERT_TRUE(SaveRecord(first, shop)); // It arrived, but the device was turned off before it deleted its own.
    const auto sent = DeliverRecords(device, shop);
    ASSERT_TRUE(sent) << sent.error;
    EXPECT_EQ(sent.value, 2);
    EXPECT_EQ(ReadRecords(shop).records.size(), 2U);
    EXPECT_TRUE(ReadRecords(device).records.empty());
}

TEST_F(Records, StayOnTheDeviceWhenTheShopCannotTakeThem) {
    ASSERT_TRUE(SaveRecord(Finished(), folder_ / "device"));
    std::ofstream(folder_ / "shop") << "A file, not a folder";
    EXPECT_FALSE(DeliverRecords(folder_ / "device", folder_ / "shop"));
    EXPECT_EQ(ReadRecords(folder_ / "device").records.size(), 1U);
}

TEST_F(Records, AreSafeInSpreadsheets) {
    const auto csv = ToCsv({Finished()});
    EXPECT_EQ(std::ranges::count(csv, '\n'), 3);
    EXPECT_NE(csv.find("\"-0.5\",\"mm\",\"PG-22\",\"ok\""), std::string::npos) << csv;
    EXPECT_NE(csv.find("\"'=Agreed, \"\"as is\"\"\""), std::string::npos) << csv;
}

} // namespace
