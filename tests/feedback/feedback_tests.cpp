#include "instructor/checklists/files.hpp"
#include "instructor/feedback/feedback.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace {

using namespace instructor::feedback;
using namespace std::chrono_literals;
using instructor::checklists::ReadFile;
namespace fs = std::filesystem;

class FeedbackFolder : public ::testing::Test {
protected:
    FeedbackFolder() : folder_(fs::temp_directory_path() / (std::string("instructor_feedback_") + ::testing::UnitTest::GetInstance()->current_test_info()->name())) {
        fs::remove_all(folder_);
    }
    ~FeedbackFolder() override {
        std::error_code ignored;
        fs::remove_all(folder_, ignored);
    }

    static Note Example(const std::string& id = "20261231T120000Z__a1") {
        Note note;
        note.id = id;
        note.kind = Kind::Fastener;
        note.text = "The screw is too long \xE2\x80\x93 M6 x 30 fits";
        note.about = {"Socket head cap screw, M6 x 45", "Post"};
        note.name = "Sam";
        note.instruction = "Stand";
        note.step = "step-2";
        note.stepTitle = "Post";
        note.stepNumber = 2;
        note.place = "Station 1, Left side";
        note.written = {std::chrono::sys_days{2026y / 12 / 31} + 12h, -300min};
        return note;
    }

    fs::path folder_;
    fs::path shop_ = folder_ / "shop";
    fs::path device_ = folder_ / "device";
};

TEST_F(FeedbackFolder, KeepsANoteWithItsPicture) {
    const auto saved = SaveNote(Example(), "picture", shop_);
    ASSERT_TRUE(saved) << saved.error;
    const auto found = ReadFeedback(shop_);
    EXPECT_TRUE(found.problems.empty());
    ASSERT_EQ(found.messages.size(), 1U);
    auto expected = Example();
    expected.hasPicture = true;
    EXPECT_EQ(found.messages[0].note, expected);
    EXPECT_EQ(found.messages[0].StateNow(), State::Open);
    EXPECT_EQ(ReadFile(PictureOf(found.messages[0].note, shop_)), "picture");
    auto other = Example();
    other.text = "Changed";
    EXPECT_FALSE(SaveNote(other, "picture", shop_)) << "Notes are never changed";
    EXPECT_TRUE(PictureOf(Example(), shop_).empty()) << "This one has none";
}

TEST_F(FeedbackFolder, TheLastAnswerCounts) {
    ASSERT_TRUE(SaveNote(Example(), "", shop_));
    const auto noon = Example().written;
    ASSERT_TRUE(SaveAnswer({"b", Example().id, State::Open, "Look again", "Kim", {noon.utc + 2h, {}}}, shop_));
    ASSERT_TRUE(SaveAnswer({"c", Example().id, State::Done, "", "Kim", {noon.utc + 1h, {}}}, shop_));
    ASSERT_TRUE(SaveAnswer({"d", "of-another", State::Declined, "", "", noon}, shop_));
    const auto found = ReadFeedback(shop_);
    ASSERT_EQ(found.messages.size(), 1U);
    ASSERT_EQ(found.messages[0].answers.size(), 2U);
    EXPECT_EQ(found.messages[0].StateNow(), State::Open);
    EXPECT_EQ(found.messages[0].answers.back().text, "Look again");
}

TEST_F(FeedbackFolder, ShowsTheLatestFirstAndNamesDamagedFiles) {
    auto later = Example("later");
    later.written.utc += 1h;
    ASSERT_TRUE(SaveNote(Example(), "", shop_));
    ASSERT_TRUE(SaveNote(later, "", shop_));
    std::ofstream(shop_ / "notes" / "bad.json") << "{}";
    const auto found = ReadFeedback(shop_);
    ASSERT_EQ(found.messages.size(), 2U);
    EXPECT_EQ(found.messages[0].note.id, "later");
    ASSERT_EQ(found.problems.size(), 1U);
    EXPECT_NE(found.problems[0].find("bad.json"), std::string::npos);
    EXPECT_TRUE(ReadFeedback(folder_ / "none").problems.empty()) << "Nobody has written yet";
}

TEST_F(FeedbackFolder, NotesWaitOnTheDeviceForTheShop) {
    ASSERT_TRUE(SaveNote(Example("a"), "one", device_));
    ASSERT_TRUE(SaveNote(Example("b"), "", device_));
    auto arrived = Example("a");
    ASSERT_TRUE(SaveNote(arrived, "one", shop_)) << "The device was turned off right after copying it";
    const auto sent = DeliverNotes(device_, shop_);
    ASSERT_TRUE(sent) << sent.error;
    EXPECT_EQ(sent.value, 2);
    EXPECT_TRUE(ReadFeedback(device_).messages.empty());
    EXPECT_TRUE(fs::is_empty(device_ / "pictures"));
    EXPECT_EQ(ReadFeedback(shop_).messages.size(), 2U);
    EXPECT_EQ(DeliverNotes(device_, shop_).value, 0);
    EXPECT_EQ(DeliverNotes(folder_ / "none", shop_).value, 0);
}

TEST_F(FeedbackFolder, ANoteThatCannotArriveStays) {
    ASSERT_TRUE(SaveNote(Example(), "one", device_));
    fs::create_directories(folder_);
    std::ofstream(shop_) << "A file where the folder should be";
    EXPECT_FALSE(DeliverNotes(device_, shop_));
    EXPECT_EQ(ReadFeedback(device_).messages.size(), 1U);
}

TEST_F(FeedbackFolder, IdsNeverLeadOutOfTheFolder) {
    EXPECT_FALSE(SaveNote(Example("../outside"), "", shop_));
    EXPECT_FALSE(SaveAnswer({"a", "../outside", State::Done, "", "", {}}, shop_));
    EXPECT_FALSE(NoteFromJson(ToJson(Example("../outside"))));
    const auto id = instructor::checklists::NewFileId(Example().written, "../Station 1");
    EXPECT_TRUE(instructor::checklists::IsSafeId(id));
    EXPECT_NE(id, instructor::checklists::NewFileId(Example().written, "../Station 1"));
}

} // namespace
