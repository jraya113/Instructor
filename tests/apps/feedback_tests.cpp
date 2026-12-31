// Notes to the author in Operator. The main function is in checklist_view_tests.cpp.

#include "feedback_box.hpp"
#include "marked_picture.hpp"
#include "player.hpp"
#include "shop_place.hpp"

#include <gtest/gtest.h>

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <filesystem>
#include <memory>

namespace {

using namespace instructor;
using tablet::FeedbackBox;
using tablet::MarkedPicture;
using tablet::Player;

QImage Gray(int width, int height) {
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::gray);
    return image;
}

TEST(MarkedPicture, TakesCirclesAndTaps) {
    QQuickWindow window;
    window.resize(400, 400);
    MarkedPicture picture(window.contentItem());
    picture.setSize(QSizeF(400, 400));
    picture.SetPicture(Gray(800, 400)); // It has 400 x 200 points in the middle, from y = 100 on.
    QSignalSpy marked(&picture, &MarkedPicture::marked);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));

    QTest::mouseClick(&window, Qt::LeftButton, {}, {200, 20});
    EXPECT_EQ(picture.Marks(), 0) << "Beside the picture";
    QTest::mouseClick(&window, Qt::LeftButton, {}, {100, 200});
    ASSERT_EQ(picture.Marks(), 1);
    EXPECT_NEAR(marked.at(0).at(0).toDouble(), 0.25, 0.01);
    EXPECT_NEAR(marked.at(0).at(1).toDouble(), 0.5, 0.01);
    const auto isRed = [](const QColor& color) { return color.red() > 180 && color.green() < 90; };
    auto drawn = picture.Drawn();
    ASSERT_EQ(drawn.size(), QSize(800, 400));
    EXPECT_TRUE(isRed(drawn.pixelColor(200 + 24, 200))) << "A ring around the finger";
    EXPECT_FALSE(isRed(drawn.pixelColor(200, 200)));

    QTest::mousePress(&window, Qt::LeftButton, {}, {250, 150});
    for (const auto& place : {QPoint(350, 150), QPoint(350, 250), QPoint(250, 250)}) {
        QTest::mouseMove(&window, place);
    }
    QTest::mouseRelease(&window, Qt::LeftButton, {}, {250, 250});
    ASSERT_EQ(picture.Marks(), 2);
    EXPECT_NEAR(marked.at(1).at(0).toDouble(), 0.75, 0.01) << "The middle of what it goes around";
    drawn = picture.Drawn();
    EXPECT_TRUE(isRed(drawn.pixelColor(700, 200)));
    picture.undo();
    picture.undo();
    picture.undo();
    EXPECT_EQ(picture.Marks(), 0);
    EXPECT_EQ(picture.Drawn(), Gray(800, 400));
}

/// Also finds what a Repeater made, which is no child of `item` for Qt.
QQuickItem* FindItem(QQuickItem* item, const QString& name) {
    if (item->objectName() == name) {
        return item;
    }
    for (auto* child : item->childItems()) {
        if (auto* found = FindItem(child, name)) {
            return found;
        }
    }
    return nullptr;
}

class FeedbackView : public ::testing::Test {
protected:
    FeedbackView() {
        std::filesystem::remove_all(feedback::FeedbackIn(shared::DeviceFolder()));
        shared::SetShopFolder({});
        core::Project project;
        project.title = "Stand";
        project.AddStep(0).title = "Plate";
        auto& post = project.AddStep(1);
        post.title = "Post";
        post.tools = {{"Torque wrench", "25 Nm", 1, {}}};
        player_.ShowProject(project);
        player_.next();
        box_.SetPlayer(&player_);
        QQmlComponent component(&engine_);
        component.loadFromModule("Instructor.Tablet", "FeedbackView");
        made_.reset(component.createWithInitialProperties({{QStringLiteral("box"), QVariant::fromValue(&box_)}}));
        view_ = qobject_cast<QQuickItem*>(made_.get());
        EXPECT_NE(view_, nullptr) << component.errorString().toStdString();
        window_.resize(1200, 700);
        view_->setParentItem(window_.contentItem());
        view_->setSize(QSizeF(1200, 700));
        window_.show();
    }
    ~FeedbackView() override {
        box_.WaitUntilRead();
        shared::SetShopFolder({});
        std::filesystem::remove_all(feedback::FeedbackIn(shared::DeviceFolder()));
    }

    void Click(const char* name) {
        auto* button = FindItem(view_, QString::fromUtf8(name));
        ASSERT_NE(button, nullptr) << name;
        QMetaObject::invokeMethod(button, "clicked");
    }

    Player player_;
    FeedbackBox box_;
    QQmlEngine engine_;
    std::unique_ptr<QObject> made_;
    QQuickItem* view_ = nullptr;
    QQuickWindow window_;
};

TEST_F(FeedbackView, SendsWhatIsWrongWithTheStep) {
    const QTemporaryDir shop;
    box_.begin(view_);
    ASSERT_TRUE(box_.IsOpen());
    EXPECT_FALSE(box_.Screen().isNull());
    Click("sendFeedbackButton");
    EXPECT_TRUE(box_.IsOpen()) << "Nobody knows yet what is the matter";
    EXPECT_FALSE(box_.Problem().isEmpty());
    Click("kind-tool");
    Click("sendFeedbackButton");
    EXPECT_TRUE(box_.IsOpen()) << "Which tool?";
    Click("thing-Torque wrench, 25 Nm");
    QMetaObject::invokeMethod(view_, "choose", QVariant(QStringLiteral("Bolt")));
    FindItem(view_, "feedbackText")->setProperty("text", "It needs 30 Nm");
    FindItem(view_, "feedbackName")->setProperty("text", "Sam");
    Click("sendFeedbackButton");
    EXPECT_FALSE(box_.IsOpen()) << box_.Problem().toStdString();

    ASSERT_TRUE(QTest::qWaitFor([&] { return box_.Notes().size() == 1; }));
    EXPECT_TRUE(box_.Notes().at(0).toMap().value("waits").toBool()) << "There is no shop folder yet";
    EXPECT_FALSE(box_.Result().isEmpty());
    shared::SetShopFolder(shop.path());
    box_.refresh();
    ASSERT_TRUE(QTest::qWaitFor([&] { return box_.Notes().size() == 1 && !box_.Notes().at(0).toMap().value("waits").toBool(); }));

    const auto folder = feedback::FeedbackIn(shared::ShopFolder());
    auto found = feedback::ReadFeedback(folder);
    ASSERT_EQ(found.messages.size(), 1U);
    const auto& note = found.messages[0].note;
    EXPECT_EQ(note.kind, feedback::Kind::Tool);
    EXPECT_EQ(note.text, "It needs 30 Nm");
    EXPECT_EQ(note.about, (std::vector<std::string>{"Torque wrench, 25 Nm", "Bolt"}));
    EXPECT_EQ(note.name, "Sam");
    EXPECT_EQ(note.instruction, "Stand");
    EXPECT_EQ(note.step, player_.Project()->steps[1].id);
    EXPECT_EQ(note.stepNumber, 2);
    EXPECT_TRUE(note.place.empty());
    const QImage picture(QString::fromStdU16String(feedback::PictureOf(note, folder).u16string()));
    EXPECT_FALSE(picture.isNull());

    ASSERT_TRUE(feedback::SaveAnswer({"answer", note.id, feedback::State::Done, "Thank you", "Kim", shared::Now()}, folder));
    box_.refresh();
    ASSERT_TRUE(QTest::qWaitFor([&] { return box_.Notes().at(0).toMap().value("state") == "done"; }));
    EXPECT_EQ(box_.Notes().at(0).toMap().value("answer"), "Thank you");
    player_.previous();
    EXPECT_TRUE(box_.Notes().isEmpty()) << "It belongs to the other step";
}

TEST_F(FeedbackView, CancelKeepsNothing) {
    box_.begin(view_);
    Click("kind-idea");
    Click("cancelFeedbackButton");
    EXPECT_FALSE(box_.IsOpen());
    box_.begin(view_);
    EXPECT_EQ(view_->property("kind"), "") << "The next note begins anew";
    box_.cancel();
    EXPECT_TRUE(feedback::ReadFeedback(feedback::FeedbackIn(shared::DeviceFolder())).messages.empty());
}

} // namespace
