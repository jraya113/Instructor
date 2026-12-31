// Notes that operators send from their browsers, in Author. The main function is in desktop_tests.cpp.

#include "browser_notes.hpp"
#include "instructor/feedback/feedback.hpp"
#include "share_dialog.hpp"

#include <QBuffer>
#include <QCheckBox>
#include <QDir>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include <fstream>

namespace {

using namespace instructor;
using desktop::BrowserNotes;

std::string Picture(int width, int height) {
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "JPG");
    return bytes.toStdString();
}

class BrowserNotesInAuthor : public ::testing::Test {
protected:
    BrowserNotesInAuthor() {
        project_.title = "Stand";
        project_.AddStep(0).title = "Plate";
        project_.AddStep(1).title = "Post";
        project_.stations = {{"a", "Station 1", {{"l", "Left side"}}}};
        sent_ = {"tool", "It needs 30 Nm", {"Wrench"}, "Sam", project_.steps[1].id, "a", "l", Picture(80, 50)};
    }

    QTemporaryDir shop_;
    std::filesystem::path folder_ = feedback::FeedbackIn(shop_.path().toStdU16String());
    core::Project project_;
    share::BrowserNote sent_;
};

TEST_F(BrowserNotesInAuthor, GoToTheShopFolder) {
    const BrowserNotes notes(project_, folder_);
    project_.steps.clear(); // The author goes on working. The operator still sees the instruction as it was.
    EXPECT_EQ(notes(sent_), "");
    const auto found = feedback::ReadFeedback(folder_);
    ASSERT_EQ(found.messages.size(), 1U);
    const auto& note = found.messages[0].note;
    EXPECT_EQ(note.kind, feedback::Kind::Tool);
    EXPECT_EQ(note.text, "It needs 30 Nm");
    EXPECT_EQ(note.about, std::vector<std::string>{"Wrench"});
    EXPECT_EQ(note.instruction, "Stand");
    EXPECT_EQ(note.stepTitle, "Post");
    EXPECT_EQ(note.stepNumber, 2);
    EXPECT_EQ(note.place, "Station 1, Left side");
    EXPECT_EQ(QImage(QString::fromStdU16String(feedback::PictureOf(note, folder_).u16string())).size(), QSize(80, 50));
}

TEST_F(BrowserNotesInAuthor, MustMakeSense) {
    const BrowserNotes notes(project_, folder_);
    const auto isRefused = [&](auto change) {
        auto sent = sent_;
        change(sent);
        return !notes(sent).empty();
    };
    EXPECT_TRUE(isRefused([](auto& sent) { sent.kind = "other"; }));
    EXPECT_TRUE(isRefused([](auto& sent) { sent.step = "../step"; }));
    EXPECT_TRUE(isRefused([](auto& sent) { sent.picture = "\xff\xd8\xff no picture"; }));
    EXPECT_TRUE(isRefused([](auto& sent) { sent.picture = Picture(5000, 10); }));
    EXPECT_TRUE(isRefused([](auto& sent) {
        sent.text.clear();
        sent.about.clear();
        sent.picture.clear();
    }));
    EXPECT_TRUE(feedback::ReadFeedback(folder_).messages.empty());
}

TEST_F(BrowserNotesInAuthor, OnlyWhenTheAuthorAllowsThem) {
    int asked = 0;
    bool hasShop = false;
    desktop::ShareDialog dialog(
        [](const QString& folder) {
            QDir().mkpath(folder);
            return QString();
        },
        [&] {
            ++asked;
            return hasShop ? share::TakeNote(BrowserNotes(project_, folder_)) : share::TakeNote();
        },
        {{"This computer", "127.0.0.1"}}, nullptr);
    auto& allows = *dialog.findChild<QCheckBox*>("takesNotes");
    EXPECT_FALSE(allows.isChecked()) << "Off until someone turns it on";
    dialog.Start();
    EXPECT_FALSE(dialog.Address().isEmpty());
    EXPECT_FALSE(allows.isEnabled()) << "It is as it was when sharing began";
    dialog.Stop();
    EXPECT_EQ(asked, 0);

    allows.setChecked(true);
    dialog.Start();
    EXPECT_TRUE(dialog.Address().isEmpty()) << "The notes have nowhere to go";
    EXPECT_TRUE(dialog.findChild<QLabel*>("state")->text().contains("shop folder"));
    hasShop = true;
    dialog.Start();
    EXPECT_FALSE(dialog.Address().isEmpty());
}

} // namespace
