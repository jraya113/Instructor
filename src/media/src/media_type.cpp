#include "instructor/media/media_type.hpp"

#include <array>

namespace instructor::media {

namespace {

using core::MediaKind;
using namespace std::string_view_literals;

struct Start {
    std::string_view bytes;
    MediaType type;
};

constexpr std::array kStarts{
    Start{"\x89PNG\r\n\x1a\n"sv, {MediaKind::Picture, ".png"}}, Start{"\xff\xd8\xff"sv, {MediaKind::Picture, ".jpg"}},
    Start{"\x30\x26\xb2\x75"sv, {MediaKind::Video, ".wmv"}},    Start{"ID3"sv, {MediaKind::Audio, ".mp3"}},
    Start{"fLaC"sv, {MediaKind::Audio, ".flac"}},               Start{"OggS"sv, {MediaKind::Audio, ".ogg"}},
    Start{"%PDF-"sv, {MediaKind::Drawing, ".pdf"}},
};

/// SVG is XML, and DXF is text too. Both can begin with comments and spaces.
std::optional<MediaType> TypeOfText(std::string_view text) {
    if (text.starts_with("\xef\xbb\xbf")) {
        text.remove_prefix(3);
    }
    const auto start = text.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos) {
        return std::nullopt;
    }
    text.remove_prefix(start);
    if (text.starts_with('<')) {
        const bool isSvg = text.find("<svg") != std::string_view::npos && text.find("<html") == std::string_view::npos;
        return isSvg ? std::optional(MediaType{MediaKind::Drawing, ".svg"}) : std::nullopt;
    }
    const bool hasGroup = text.starts_with("0\n") || text.starts_with("0\r") || text.starts_with("999\n") || text.starts_with("999\r");
    return hasGroup && text.find("SECTION") != std::string_view::npos ? std::optional(MediaType{MediaKind::Drawing, ".dxf"}) : std::nullopt;
}

/// MP4 and its relatives name their kind in the "ftyp" box.
std::optional<MediaType> TypeOfMp4(std::string_view brand) {
    if (brand.starts_with("M4A") || brand.starts_with("M4B")) {
        return MediaType{MediaKind::Audio, ".m4a"};
    }
    if (brand == "avif" || brand == "avis" || brand == "heic" || brand == "heix" || brand == "mif1" || brand == "msf1") {
        return std::nullopt; // Pictures of a kind that Qt does not read
    }
    return MediaType{MediaKind::Video, brand == "qt  " ? ".mov"sv : ".mp4"sv};
}

} // namespace

std::optional<MediaType> TypeOf(std::string_view bytes) {
    for (const auto& start : kStarts) {
        if (bytes.starts_with(start.bytes)) {
            return start.type;
        }
    }
    if (const auto text = TypeOfText(bytes)) {
        return text;
    }
    if (bytes.size() < 12) {
        return std::nullopt;
    }
    if (bytes.substr(4, 4) == "ftyp") {
        return TypeOfMp4(bytes.substr(8, 4));
    }
    if (bytes.starts_with("RIFF")) {
        const auto form = bytes.substr(8, 4);
        return form == "WAVE"   ? std::optional(MediaType{MediaKind::Audio, ".wav"})
               : form == "AVI " ? std::optional(MediaType{MediaKind::Video, ".avi"})
                                : std::nullopt;
    }
    if (bytes.starts_with("\x1a\x45\xdf\xa3"sv)) {
        const bool isWebm = bytes.substr(0, 64).find("webm") != std::string_view::npos;
        return MediaType{MediaKind::Video, isWebm ? ".webm"sv : ".mkv"sv};
    }
    // Sound without a header starts with 11 set bits. The next ones tell MP3 from AAC.
    const auto second = static_cast<unsigned char>(bytes[1]);
    if (static_cast<unsigned char>(bytes[0]) == 0xff && (second & 0xe0U) == 0xe0U) {
        return MediaType{MediaKind::Audio, (second & 0x06U) == 0 ? ".aac"sv : ".mp3"sv};
    }
    return std::nullopt;
}

} // namespace instructor::media
