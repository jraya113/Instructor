// The page for the notes of operators in Author. The main function is in desktop_tests.cpp.

#include "feedback_page.hpp"
#include "shop_place.hpp"

#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <gtest/gtest.h>

namespace {

using namespace instructor;
using desktop::FeedbackPage;
using feedback::State;

template <typename Widget>
Widget& Find(QWidget& window, const char* name) {
    auto* found = window.findChild<Widget*>(QString::fromLatin1(name));
    EXPECT_NE(found, nullptr) << name;
    return *found;
}

class Feedback : public ::testing::Test {
protected:
    Feedback() {
        shared::SetShopFolder(shop_.path());
        project_.title = "Stand";
        project_.AddStep(0).title = "Plate";
        project_.AddStep(1).title = "Post";
    }
    ~Feedback() override { shared::SetShopFolder(before_); }

    void Write(const std::string& id, const std::string& instruction, std::size_t step, bool hasPicture = false) {
        feedback::Note note;
        note.id = id;
        note.kind = feedback::Kind::Tool;
        note.text = "Use the 6 mm key";
        note.instruction = instruction;
        note.step = project_.steps.at(step).id;
        note.stepTitle = project_.steps[step].title;
        note.stepNumber = static_cast<int>(step) + 1;
        note.written = shared::Now();
        const auto saved = feedback::SaveNote(note, hasPicture ? Picture() : std::string(), Folder());
        ASSERT_TRUE(saved) << saved.error;
    }
    static std::string Picture() {
        QImage image(1600, 1000, QImage::Format_RGB32);
        image.fill(Qt::red);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "JPG");
        return bytes.toStdString();
    }
    [[nodiscard]] std::filesystem::path Folder() const { return feedback::FeedbackIn(shared::ShopFolder()); }
    static void Read(FeedbackPage& page) {
        page.Refresh();
        page.WaitUntilRead();
        QCoreApplication::processEvents();
    }

    QString before_ = QString::fromStdU16String(shared::ShopFolder().u16string());
    QTemporaryDir shop_;
    core::Project project_;
};

TEST_F(Feedback, LeadsToTheStepAlsoAfterItMoved) {
    Write("a", "Stand", 1);
    Write("b", "Another", 0);
    project_.MoveStep(1, 0);
    FeedbackPage page;
    page.SetProject(&project_);
    QSignalSpy counted(&page, &FeedbackPage::counted);
    QSignalSpy wanted(&page, &FeedbackPage::stepWanted);
    Read(page);
    ASSERT_FALSE(counted.isEmpty());
    EXPECT_EQ(counted.last().at(0).toInt(), 1);
    ASSERT_EQ(page.Shown().size(), 1U);
    EXPECT_TRUE(wanted.isEmpty()) << "Only a choice of the author goes to a step";
    auto& list = Find<QTreeWidget>(page, "feedbackList");
    EXPECT_EQ(list.topLevelItem(0)->text(0), "1 Post");
    list.setCurrentItem(list.topLevelItem(0));
    ASSERT_EQ(wanted.count(), 1);
    EXPECT_EQ(wanted.at(0).at(0).toULongLong(), 0U);
    const auto text = Find<QLabel>(page, "feedbackText").text();
    EXPECT_TRUE(text.contains("Use the 6 mm key"));
    EXPECT_TRUE(text.contains("It was step 2 then")) << text.toStdString();

    project_.RemoveStep(0);
    Find<QCheckBox>(page, "feedbackEverywhere").setChecked(true);
    EXPECT_EQ(page.Shown().size(), 2U);
    EXPECT_EQ(wanted.count(), 1);
    QStringList steps{list.topLevelItem(0)->text(0), list.topLevelItem(1)->text(0)};
    EXPECT_TRUE(steps.contains("2 Post (removed)")) << steps.join("; ").toStdString();
    EXPECT_TRUE(steps.contains("Another: 1 Plate")) << steps.join("; ").toStdString();
}

TEST_F(Feedback, TheAuthorAnswers) {
    Write("a", "Stand", 1);
    FeedbackPage page;
    page.SetProject(&project_);
    Read(page);
    auto& list = Find<QTreeWidget>(page, "feedbackList");
    ASSERT_EQ(list.topLevelItemCount(), 1);
    list.setCurrentItem(list.topLevelItem(0));
    Find<QLineEdit>(page, "feedbackAnswer").setText("Thank you");
    Find<QPushButton>(page, "feedbackDone").click();
    page.WaitUntilRead();
    QCoreApplication::processEvents();
    EXPECT_TRUE(page.Shown().empty()) << "Only open notes are in the list";
    const auto found = feedback::ReadFeedback(Folder());
    ASSERT_EQ(found.messages.size(), 1U);
    EXPECT_EQ(found.messages[0].StateNow(), State::Done);
    EXPECT_EQ(found.messages[0].answers.at(0).text, "Thank you");

    Find<QComboBox>(page, "whichFeedback").setCurrentIndex(1);
    ASSERT_EQ(page.Shown().size(), 1U);
    list.setCurrentItem(list.topLevelItem(0));
    EXPECT_FALSE(Find<QPushButton>(page, "feedbackReopen").isHidden());
    EXPECT_TRUE(Find<QPushButton>(page, "feedbackDone").isHidden());
}

TEST_F(Feedback, AChosenNoteDoesNotWidenThePanel) {
    Write("a", "Stand", 1, true);
    FeedbackPage page;
    page.SetProject(&project_);
    Read(page);
    page.resize(280, 700);
    page.show();
    const int before = page.minimumSizeHint().width();
    auto& list = Find<QTreeWidget>(page, "feedbackList");
    list.setCurrentItem(list.topLevelItem(0));
    QCoreApplication::processEvents();
    const auto& picture = Find<QPushButton>(page, "feedbackPicture");
    ASSERT_TRUE(picture.isVisible());
    EXPECT_LE(page.minimumSizeHint().width(), before);
    EXPECT_LE(picture.iconSize().width(), page.width());
}

TEST_F(Feedback, SaysWhenTheShopFolderIsAway) {
    shared::SetShopFolder(shop_.filePath("none"));
    FeedbackPage page;
    Read(page);
    EXPECT_FALSE(Find<QLabel>(page, "feedbackProblem").text().isEmpty());
}

} // namespace
