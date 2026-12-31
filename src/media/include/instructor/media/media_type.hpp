#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace instructor::media {

struct MediaType {
    core::MediaKind kind;
    std::string_view ending; // Such as ".mp4"

    friend bool operator==(const MediaType&, const MediaType&) = default;
};

/// How many bytes `TypeOf` needs at most. An SVG file can have comments before its first element.
inline constexpr std::size_t kStartOfFile = 4096;

/// True for an MP4 or MOV file with H.265 video, also called HEVC. New phones often make these, and many browsers do not
/// play them. Needs the whole file, because phones write what is in it at the end.
[[nodiscard]] bool IsHevc(std::string_view file);

/// What a file is, from its first bytes, because its name can be wrong. Empty for files that a step cannot show.
[[nodiscard]] std::optional<MediaType> TypeOf(std::string_view bytes);

} // namespace instructor::media
