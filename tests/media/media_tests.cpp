#include "instructor/media/media_type.hpp"
#include "instructor/media/wav.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>

extern "C" {
#include <libavcodec/avcodec.h>
}

namespace {

using namespace std::string_view_literals;
using instructor::core::MediaKind;
using instructor::media::IsHevc;
using instructor::media::MakeWav;
using instructor::media::MediaType;
using instructor::media::TypeOf;

TEST(MediaTypes, AreKnownByTheFirstBytes) {
    EXPECT_EQ(TypeOf("\x89PNG\r\n\x1a\n...."sv), (MediaType{MediaKind::Picture, ".png"}));
    EXPECT_EQ(TypeOf("\0\0\0\x18" "ftypisom"sv), (MediaType{MediaKind::Video, ".mp4"}));
    EXPECT_EQ(TypeOf("\0\0\0\x18" "ftypqt  "sv), (MediaType{MediaKind::Video, ".mov"}));
    EXPECT_EQ(TypeOf("\0\0\0\x18" "ftypM4A "sv), (MediaType{MediaKind::Audio, ".m4a"}));
    EXPECT_EQ(TypeOf("RIFF....AVI "sv), (MediaType{MediaKind::Video, ".avi"}));
    EXPECT_EQ(TypeOf("RIFF....WAVE"sv), (MediaType{MediaKind::Audio, ".wav"}));
    EXPECT_EQ(TypeOf("%PDF-1.7\n"sv), (MediaType{MediaKind::Drawing, ".pdf"}));
    EXPECT_EQ(TypeOf("<?xml version=\"1.0\"?>\n<!-- Made by hand -->\n<svg>"sv), (MediaType{MediaKind::Drawing, ".svg"}));
    EXPECT_EQ(TypeOf("  0\r\nSECTION\r\n  2\r\nHEADER"sv), (MediaType{MediaKind::Drawing, ".dxf"}));
    EXPECT_EQ(TypeOf("<html><svg></svg></html>"sv), std::nullopt);
    EXPECT_EQ(TypeOf("\x1a\x45\xdf\xa3........webm"sv), (MediaType{MediaKind::Video, ".webm"}));
    EXPECT_EQ(TypeOf("\xff\xfb\x90\x64........"sv), (MediaType{MediaKind::Audio, ".mp3"}));
    EXPECT_EQ(TypeOf("\xff\xf1\x50\x80........"sv), (MediaType{MediaKind::Audio, ".aac"}));
    for (const auto other : {""sv, "RIFF"sv, "RIFF....WEBP"sv, "\0\0\0\x18" "ftypheic"sv, "Just some text"sv}) {
        EXPECT_EQ(TypeOf(other), std::nullopt) << other;
    }
}

/// An MP4 file with a box of pictures first, as phones write it, and then the box that describes them
std::string Mp4(std::string_view format) {
    const auto box = [](std::string_view name, const std::string& content) {
        return std::string("\0\0\0"sv) + static_cast<char>(content.size() + 8) + std::string(name) + content;
    };
    const auto formats = box("stsd", std::string("\0\0\0\0\0\0\0\1"sv) + box(format, "...."));
    return box("ftyp", "isom") + box("mdat", "stsd............hvc1") + box("moov", formats);
}

TEST(MediaTypes, KnowsHevcVideos) {
    EXPECT_TRUE(IsHevc(Mp4("hvc1")));
    EXPECT_TRUE(IsHevc(Mp4("hev1")));
    EXPECT_FALSE(IsHevc(Mp4("avc1"))) << "Only the description counts";
    EXPECT_FALSE(IsHevc(Mp4("hvc1").substr(0, 60))) << "Cut off";
    EXPECT_FALSE(IsHevc("\0\0\0\0ftypisom\0\0\0\0moov"sv));
    EXPECT_FALSE(IsHevc(""));
}

TEST(Wav, HasAHeaderAndLowBytesFirst) {
    const std::array<std::int16_t, 4> samples{0x0102, -1, 0, 3};
    const auto file = MakeWav(samples, 48000, 2);
    ASSERT_TRUE(file) << file.error;
    const std::string_view bytes = file.value;
    ASSERT_EQ(bytes.size(), 44U + 8U);
    EXPECT_EQ(bytes.substr(0, 16), "RIFF\x2c\0\0\0WAVEfmt "sv);
    EXPECT_EQ(bytes.substr(16, 20), "\x10\0\0\0\x01\0\x02\0\x80\xbb\0\0\0\xee\x02\0\x04\0\x10\0"sv);
    EXPECT_EQ(bytes.substr(36), "data\x08\0\0\0\x02\x01\xff\xff\0\0\x03\0"sv);
    EXPECT_EQ(TypeOf(bytes), (MediaType{MediaKind::Audio, ".wav"}));
    EXPECT_FALSE(MakeWav({}, 48000, 1));
}

// The app may be sold without its source, so FFmpeg must be built without its GPL parts.
TEST(FFmpeg, IsUnderTheLgpl) {
    EXPECT_TRUE(std::string_view(avcodec_license()).starts_with("LGPL")) << avcodec_license();
}

#ifdef __linux__
// H.264 has patents, and its encoders would have to come with the app. See docs/THIRD_PARTY.md. The camera in Author uses VP8.
TEST(FFmpeg, HasNoEncoderForH264) {
    EXPECT_EQ(avcodec_find_encoder(AV_CODEC_ID_H264), nullptr);
    EXPECT_EQ(avcodec_find_encoder(AV_CODEC_ID_HEVC), nullptr);
    EXPECT_NE(avcodec_find_encoder(AV_CODEC_ID_VP8), nullptr);
    EXPECT_NE(avcodec_find_encoder(AV_CODEC_ID_OPUS), nullptr);
}
#endif

// Cameras, phones and screen recorders write these.
TEST(FFmpeg, ReadsTheCommonFormats) {
    for (const auto id : {AV_CODEC_ID_H264, AV_CODEC_ID_HEVC, AV_CODEC_ID_MPEG4, AV_CODEC_ID_VP8, AV_CODEC_ID_VP9, AV_CODEC_ID_WMV3, AV_CODEC_ID_VC1,
                          AV_CODEC_ID_AAC, AV_CODEC_ID_MP3, AV_CODEC_ID_FLAC, AV_CODEC_ID_VORBIS, AV_CODEC_ID_OPUS, AV_CODEC_ID_WMAV2}) {
        EXPECT_NE(avcodec_find_decoder(id), nullptr) << avcodec_get_name(id);
    }
}
} // namespace
