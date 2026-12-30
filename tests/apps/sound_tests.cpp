#include "audio_converter.hpp"
#include "clip_player.hpp"
#include "instructor/media/wav.hpp"

#include <gtest/gtest.h>

#include <QBuffer>
#include <QDataStream>
#include <QGuiApplication>
#include <QImage>
#include <QSignalSpy>
#include <QTest>
#include <QVideoFrame>
#include <QVideoSink>

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

using instructor::shared::AudioConverter;
using instructor::shared::ClipPlayer;

constexpr int kWidth = 64;
constexpr int kHeight = 48;

QByteArray Chunk(const char* name, const QByteArray& content) {
    QByteArray out(name, 4);
    QDataStream stream(&out, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << static_cast<quint32>(content.size());
    out.append(content);
    return content.size() % 2 == 0 ? out : out + '\0';
}

QByteArray Numbers(const std::vector<quint32>& numbers) {
    QByteArray out;
    QDataStream stream(&out, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    for (const auto number : numbers) {
        stream << number;
    }
    return out;
}

/// An AVI file of one second in one color. Its frames are JPEG pictures, so no encoder is needed.
QByteArray RedVideo() {
    constexpr quint32 kFrames = 25;
    constexpr quint32 kMicroseconds = 1000000 / kFrames;
    QImage picture(kWidth, kHeight, QImage::Format_RGB32);
    picture.fill(Qt::red);
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    EXPECT_TRUE(picture.save(&buffer, "JPG"));

    const auto size = static_cast<quint32>(jpeg.size());
    const auto header = Numbers({kMicroseconds, 0, 0, 0, kFrames, 0, 1, size, kWidth, kHeight, 0, 0, 0, 0});
    const auto stream = QByteArray("vidsMJPG") + Numbers({0, 0, 0, 1, kFrames, 0, kFrames, size, 0xffffffffU, 0, 0, kWidth | (kHeight << 16)});
    const auto format = Numbers({40, kWidth, kHeight, 1 | (24U << 16)}) + "MJPG" + Numbers({kWidth * kHeight * 3, 0, 0, 0, 0});
    const auto streams = Chunk("LIST", "strl" + Chunk("strh", stream) + Chunk("strf", format));
    QByteArray frames("movi");
    for (quint32 i = 0; i < kFrames; ++i) {
        frames += Chunk("00dc", jpeg);
    }
    return Chunk("RIFF", "AVI " + Chunk("LIST", "hdrl" + Chunk("avih", header) + streams) + Chunk("LIST", frames));
}

TEST(AudioConverter, GivesAWavFileOfTheSameLength) {
    const auto wav = instructor::media::MakeWav(std::vector<std::int16_t>(48000, 1000), 48000, 1);
    ASSERT_TRUE(wav) << wav.error;
    AudioConverter converter(QByteArray::fromStdString(wav.value));
    QSignalSpy converted(&converter, &AudioConverter::converted);
    QSignalSpy failed(&converter, &AudioConverter::failed);
    converter.Start();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !converted.isEmpty() || !failed.isEmpty(); }, 10000));
    ASSERT_TRUE(failed.isEmpty()) << failed.at(0).at(0).toString().toStdString();
    EXPECT_EQ(converted.at(0).at(0).toByteArray().size(), static_cast<qsizetype>(wav.value.size()));
}

TEST(AudioConverter, SaysWhenThereIsNoSound) {
    AudioConverter converter("This is no sound.");
    QSignalSpy failed(&converter, &AudioConverter::failed);
    converter.Start();
    EXPECT_TRUE(QTest::qWaitFor([&] { return !failed.isEmpty(); }, 10000));
}

TEST(ClipPlayer, SaysWhenAClipIsDamaged) {
    ClipPlayer player;
    QSignalSpy failed(&player, &ClipPlayer::failed);
    player.Play("This is no video.", QStringLiteral("clip.mp4"));
    EXPECT_TRUE(QTest::qWaitFor([&] { return !failed.isEmpty(); }, 10000));
    EXPECT_FALSE(player.IsPlaying());
}

TEST(ClipPlayer, ShowsTheFramesOfAVideo) {
    QVideoSink screen;
    QImage last;
    QObject::connect(&screen, &QVideoSink::videoFrameChanged, &screen, [&last](const QVideoFrame& frame) {
        if (frame.isValid()) {
            last = frame.toImage();
        }
    });
    ClipPlayer player;
    QSignalSpy failed(&player, &ClipPlayer::failed);
    QSignalSpy playing(&player, &ClipPlayer::playingChanged);
    player.Play(RedVideo(), QStringLiteral("red.avi"), &screen);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !last.isNull() || !failed.isEmpty(); }, 10000)) << "No frame came";
    ASSERT_TRUE(failed.isEmpty()) << failed.at(0).at(0).toString().toStdString();
    EXPECT_EQ(last.size(), QSize(kWidth, kHeight));
    const QColor middle = last.pixelColor(kWidth / 2, kHeight / 2);
    EXPECT_GT(middle.red(), 200);
    EXPECT_LT(middle.green(), 60);
    EXPECT_TRUE(QTest::qWaitFor([&playing] { return playing.count() == 2; }, 10000)) << "It starts, and ends by itself";
    EXPECT_FALSE(player.IsPlaying());
}

#ifdef Q_OS_LINUX
// vcpkg builds these for PulseAudio, but only its server needs them. The app may be sold without its source, so it
// must not load them.
TEST(ClipPlayer, LoadsNoGplLibraries) {
    QVideoSink screen;
    ClipPlayer player;
    QSignalSpy playing(&player, &ClipPlayer::playingChanged);
    player.Play(RedVideo(), QStringLiteral("red.avi"), &screen);
    ASSERT_TRUE(QTest::qWaitFor([&playing] { return !playing.isEmpty(); }, 10000));
    std::ifstream file("/proc/self/maps");
    const std::string loaded(std::istreambuf_iterator<char>(file), {});
    ASSERT_NE(loaded.find("libavcodec"), std::string::npos) << "FFmpeg is in use";
    for (const char* name : {"libfftw3", "libjack", "libgdbm", "libreadline", "libx264", "libx265", "libpostproc"}) {
        EXPECT_EQ(loaded.find(name), std::string::npos) << name;
    }
}
#endif
} // namespace

int main(int argc, char* argv[]) {
    testing::InitGoogleTest(&argc, argv);
    QGuiApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
