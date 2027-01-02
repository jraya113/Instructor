// Pictures and videos that are taken in Author. These tests turn on no camera and no microphone: they draw the frames.

#include "camera_dialog.hpp"
#include "instructor/media/media_type.hpp"
#include "main_window.hpp"
#include "media_file.hpp"
#include "media_list.hpp"
#include "phone_dialog.hpp"
#include "step_editor.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

#include <QBuffer>
#include <QCheckBox>
#include <QFile>
#include <QLabel>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoFrameInput>

#include <string>

namespace {

using instructor::core::MediaKind;
using instructor::desktop::CameraDialog;
using instructor::desktop::MainWindow;
using instructor::desktop::PhoneDialog;
using instructor::test::TestFolder;

constexpr QSize kFrame{320, 240};
constexpr int kLongest = 15000; // Milliseconds to wait

QImage Red() {
    QImage picture(kFrame, QImage::Format_RGB32);
    picture.fill(Qt::red);
    return picture;
}

/// Sends 25 red frames per second, like a camera
class RedCamera {
public:
    RedCamera() {
        timer_.setInterval(40);
        QObject::connect(&timer_, &QTimer::timeout, &timer_, [this] {
            QVideoFrame frame(Red());
            frame.setStartTime(time_);
            time_ += 40'000;
            frame.setEndTime(time_);
            input.sendVideoFrame(frame);
        });
        timer_.start();
    }
    QVideoFrameInput input;

private:
    QTimer timer_;
    qint64 time_ = 0; // Microseconds
};

QPushButton& Button(QWidget& window, const char* name) {
    return *window.findChild<QPushButton*>(QString::fromLatin1(name));
}

TEST(CameraDialog, SaysThatThereIsNoCamera) {
    CameraDialog dialog({}, nullptr);
    EXPECT_FALSE(dialog.findChild<QLabel*>("state")->text().isEmpty());
    EXPECT_FALSE(Button(dialog, "takePicture").isEnabled());
    EXPECT_FALSE(Button(dialog, "takeVideo").isEnabled());
}

TEST(CameraDialog, TakesPictures) {
    RedCamera camera;
    CameraDialog dialog({}, nullptr);
    dialog.ShowFrom(camera.input);
    dialog.show();
    QImage taken;
    QObject::connect(&dialog, &CameraDialog::pictureTaken, &dialog, [&taken](const QImage& picture) { taken = picture; });
    ASSERT_TRUE(QTest::qWaitFor([&] { return Button(dialog, "takePicture").isEnabled(); }, kLongest));
    Button(dialog, "takePicture").click();
    ASSERT_EQ(taken.size(), kFrame);
    EXPECT_GT(taken.pixelColor(100, 100).red(), 200);
    EXPECT_LT(taken.pixelColor(100, 100).green(), 60);
}

TEST(CameraDialog, ClosingFinishesTheVideo) {
    RedCamera camera;
    CameraDialog dialog({}, nullptr);
    dialog.ShowFrom(camera.input);
    dialog.findChild<QCheckBox*>("withSound")->setChecked(false);
    dialog.show();
    std::string video;
    QObject::connect(&dialog, &CameraDialog::videoTaken, &dialog, [&video](const QString& path) {
        QFile file(path);
        EXPECT_TRUE(file.open(QIODevice::ReadOnly));
        video = file.readAll().toStdString();
    });
    ASSERT_TRUE(QTest::qWaitFor([&] { return Button(dialog, "takeVideo").isEnabled(); }, kLongest));
    Button(dialog, "takeVideo").click();
    QTest::qWait(1500);
    dialog.reject();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !dialog.isVisible(); }, kLongest));
    ASSERT_FALSE(video.empty()) << dialog.findChild<QLabel*>("state")->text().toStdString();
    const auto type = instructor::media::TypeOf(video);
    ASSERT_TRUE(type);
#ifdef Q_OS_WIN
    EXPECT_EQ(type->ending, ".mp4");
    EXPECT_NE(video.find("avc1"), std::string::npos) << "H.264, which browsers play";
#else
    EXPECT_EQ(type->ending, ".webm"); // The Linux package has no encoder for H.264.
    EXPECT_NE(video.find("V_VP8"), std::string::npos);
#endif
    EXPECT_FALSE(instructor::media::IsHevc(video));
}

TEST(PhoneDialog, PutsWhatArrivesIntoTheChosenStep) {
    MainWindow window;
    instructor::core::Project project;
    project.AddStep(0).title = "First";
    project.AddStep(1).title = "Second";
    window.ShowProject(std::move(project), {});
    auto& media = window.findChild<instructor::desktop::StepEditor*>()->Media();
    const auto& steps = window.Project().steps;
    const auto add = [&media](const QString& step, const QString& path) { return media.AddTaken(step.toStdString(), path); };

    PhoneDialog dialog({{}, "Pump", {{steps[0].id, "1. First"}, {steps[1].id, "2. Second"}}, steps[0].id}, add,
                       {{"This computer", "127.0.0.1"}}, nullptr); // On another network, Windows would ask about its firewall.
    dialog.show();
    ASSERT_TRUE(dialog.Address().startsWith("http://127.0.0.1:")) << dialog.findChild<QLabel*>("state")->text().toStdString();

    QNetworkAccessManager phone;
    const auto finished = [](QNetworkReply* reply) { return QTest::qWaitFor([reply] { return reply->isFinished(); }, kLongest); };
    auto* page = phone.get(QNetworkRequest(QUrl(dialog.Address())));
    ASSERT_TRUE(finished(page));
    EXPECT_TRUE(page->readAll().contains("Take a picture")) << "The page is built into Author";

    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    ASSERT_TRUE(Red().save(&buffer, "JPG"));
    QNetworkRequest request(QUrl(dialog.Address() + "files?step=" + QString::fromStdString(steps[1].id)));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
    auto* sent = phone.post(request, jpeg);
    ASSERT_TRUE(finished(sent));
    EXPECT_EQ(sent->error(), QNetworkReply::NoError);
    dialog.close(); // At once. What the phone has sent is not lost.
    EXPECT_TRUE(dialog.Address().isEmpty());

    EXPECT_TRUE(steps[0].attachments.empty());
    ASSERT_EQ(steps[1].attachments.size(), 1U);
    EXPECT_EQ(steps[1].attachments[0].kind, MediaKind::Picture);
    EXPECT_EQ(steps[1].attachments[0].media, "photo-1.jpg");
    EXPECT_EQ(window.Project().media.at("photo-1.jpg"), jpeg.toStdString());
    EXPECT_EQ(dialog.findChild<QListWidget*>("files")->count(), 1);
}

TEST(PhoneDialog, NeedsANetwork) {
    PhoneDialog dialog({{}, "Pump", {{"a", "1. First"}}, "a"}, [](const QString&, const QString&) { return QString(); }, {}, nullptr);
    EXPECT_TRUE(dialog.Address().isEmpty());
    EXPECT_FALSE(dialog.findChild<QLabel*>("state")->text().isEmpty());
}

} // namespace
