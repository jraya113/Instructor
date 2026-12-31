#pragma once

#include "spark3d/package/package.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

// The format is described in third_party/spark3d/package/FILE_FORMAT.md.
namespace instructor::spark {

/// A problem that ends the reading. The text is for the user.
struct ReadError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::string Utf8(const std::filesystem::path& path);

/// Where a document is: in a file on the disk, or in a copy of one that lies inside another file.
struct Source {
    std::filesystem::path file; // For a copy, the file that it is a copy of
    std::string inside;         // Such as "parts/Shaft". Empty for the main document
    std::shared_ptr<const std::string> copy;

    [[nodiscard]] std::string Key() const { return (copy ? "copy:" : "file:") + Utf8(file) + "#" + inside; }
};

/// One document, with the entries that belong to it.
struct Document {
    Source source;
    nlohmann::json text;
    std::optional<spark3d::package::Reader> entries; // None for an old document, which is only text
    std::optional<spark3d::package::Reader> file;    // The whole file around it
    bool isPresentation = false;
};

/// Throws a ReadError when it cannot be read.
[[nodiscard]] Document OpenDocument(Source source);

/// Finds the document that `link` names in `from`. Throws a ReadError when it may not or cannot be opened.
/// `content` is the checksum that the component has for it, if any.
[[nodiscard]] Source FollowLink(const Document& from, const std::string& link, const std::string& content = {});

/// The checksum of the document at `source`, which `component` in `from` places. Empty when it has none.
[[nodiscard]] std::string ContentOf(const Document& from, const nlohmann::json& component, const Source& source);

} // namespace instructor::spark
