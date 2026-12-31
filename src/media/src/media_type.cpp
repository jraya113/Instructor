#include "instructor/media/media_type.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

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

std::uint64_t NumberAt(std::string_view bytes, std::size_t at, std::size_t length) {
    std::uint64_t number = 0;
    for (std::size_t i = 0; i < length; ++i) {
        number = number << 8U | static_cast<unsigned char>(bytes[at + i]);
    }
    return number;
}

/// What is in the "moov" box, which describes the pictures and the sound. An MP4 file is a row of boxes. Each begins with
/// its size and its name.
std::string_view DescriptionOf(std::string_view file) {
    while (file.size() >= 8) {
        std::uint64_t size = NumberAt(file, 0, 4);
        if (size == 1 && file.size() >= 16) { // A large one has its size behind its name.
            size = NumberAt(file, 8, 8);
        }
        if (size == 0 || size > file.size()) { // Up to the end
            size = file.size();
        }
        if (file.substr(4, 4) == "moov") {
            return file.substr(0, static_cast<std::size_t>(size));
        }
        if (size < 8) {
            break;
        }
        file.remove_prefix(static_cast<std::size_t>(size));
    }
    return {};
}

} // namespace

bool IsHevc(std::string_view file) {
    constexpr std::size_t kToFormat = 16; // From the name "stsd" to that of the first format in this box
    if (file.size() < 12 || file.substr(4, 4) != "ftyp") {
        return false;
    }
    const auto description = DescriptionOf(file);
    for (auto at = description.find("stsd"); at != std::string_view::npos; at = description.find("stsd", at + 4)) {
        const auto format = description.substr(std::min(at + kToFormat, description.size()), 4);
        if (format == "hvc1" || format == "hev1" || format == "dvh1") { // The last one is for Dolby Vision.
            return true;
        }
    }
    return false;
}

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
