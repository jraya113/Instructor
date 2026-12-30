#pragma once

#include "instructor/core/project.hpp"

#include <optional>
#include <string_view>

namespace instructor::media {

struct MediaType {
    core::MediaKind kind;
    std::string_view ending; // Such as ".mp4"

    friend bool operator==(const MediaType&, const MediaType&) = default;
};

/// What a file is, from its first bytes, because its name can be wrong. Empty for files that a step cannot show.
[[nodiscard]] std::optional<MediaType> TypeOf(std::string_view bytes);

} // namespace instructor::media
