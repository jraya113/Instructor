#include "documents.hpp"

#include "spark3d/package/documents.hpp"
#include "spark3d/package/file_names.hpp"
#include "spark3d/package/json_texts.hpp"
#include "spark3d/package/linked_file.hpp"
#include "spark3d/package/revisions.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <utility>

namespace instructor::spark {

namespace {

using nlohmann::json;
namespace package = spark3d::package;

constexpr int kNewestDocument = 3;
constexpr int kNewestPresentation = 3;

std::filesystem::path PathFrom(std::string_view utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string ReadBytes(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        throw ReadError("The file " + Utf8(file.filename()) + " cannot be opened.");
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

json ParseText(const std::string& text, const std::string& name) {
    json parsed = package::IsTooDeep(text) ? json() : json::parse(text, nullptr, false);
    if (!parsed.is_object()) {
        throw ReadError("The file " + name + " is damaged.");
    }
    return parsed;
}

void CheckVersion(const json& text, int newest, const std::string& name) {
    const auto version = text.find("version");
    if (version == text.end() || !version->is_number_integer()) {
        throw ReadError("The file " + name + " is damaged.");
    }
    if (version->get<std::int64_t>() > newest) {
        throw ReadError("The file " + name + " was saved by a newer version of Spark3D than Spark Assembler can read.");
    }
}

} // namespace

std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

Document OpenDocument(Source source) {
    const std::string name = Utf8(source.file.filename());
    Document out;
    std::string problem;
    if (source.copy) {
        out.file = package::Reader::Open(*source.copy, &problem);
    } else if (package::OwnFileOf(name) == package::OwnFile::None) {
        throw ReadError(name + " is not a Spark3D file.");
    } else {
        out.file = package::Reader::OpenFile(source.file, &problem);
    }

    std::string text;
    if (out.file) {
        out.entries = source.inside.empty() ? *out.file : out.file->In(source.inside);
        if (out.entries->Names().empty()) {
            throw ReadError("The file " + name + " has no " + source.inside.substr(source.inside.rfind('/') + 1) + " in it.");
        }
        if (out.entries->Has(package::kDrawingEntry)) {
            throw ReadError(name + " is a drawing. Open the part, assembly or presentation that it shows.");
        }
        out.isPresentation = out.entries->Has(package::kPresentationEntry);
        const auto entry = out.entries->Read(out.isPresentation ? package::kPresentationEntry : package::kDocumentEntry);
        if (!entry) {
            throw ReadError("The file " + name + " is damaged, or a part in it is missing.");
        }
        text = *entry;
    } else {
        // Before Spark3D had packages, the file was the text itself.
        const std::string bytes = source.copy ? *source.copy : ReadBytes(source.file);
        if (package::IsPackage(bytes)) {
            throw ReadError("The file " + name + " cannot be read. " + problem);
        }
        text = bytes;
    }
    out.text = ParseText(text, name);
    const auto format = out.text.value("format", json());
    if (format == "SPARK3D presentation") {
        out.isPresentation = true;
    } else if (format != "SPARK3D document") {
        throw ReadError("The file " + name + " is not a part, an assembly or a presentation of Spark3D.");
    }
    CheckVersion(out.text, out.isPresentation ? kNewestPresentation : kNewestDocument, name);
    out.source = std::move(source);
    return out;
}

Source FollowLink(const Document& from, const std::string& link, const std::string& content) {
    if (link.starts_with('#')) { // In the same file
        return {from.source.file, link.substr(1), from.source.copy};
    }
    // The copy is what the assembly was made with, also when the part has changed since.
    if (!content.empty() && from.file) {
        if (auto copy = from.file->Read("linked/" + content + ".SPARK")) {
            return {PathFrom(link), {}, std::make_shared<const std::string>(std::move(*copy))};
        }
    }
    // Windows would sign in to that computer by itself, which a file from someone else must not cause.
    if (const auto server = package::ServerOf(link); !server.empty() && server != package::ServerOf(Utf8(from.source.file))) {
        throw ReadError("It is on another computer (" + server + ").");
    }
    const auto place = package::PlaceOf(from.source.file.parent_path() / PathFrom(link));
    auto file = package::PresentFile(place.file);
    std::error_code failed;
    if (!std::filesystem::is_regular_file(file, failed)) {
        throw ReadError("The file " + Utf8(file.filename()) + " is missing.");
    }
    return {std::move(file), place.inside, nullptr};
}

std::string ContentOf(const Document& from, const json& component, const Source& source) {
    if (component.at("component").get_ref<const std::string&>().starts_with('#')) {
        return source.copy ? package::ContentIn(*from.file, source.inside) : package::ContentAt(package::AddressOf({source.file, source.inside}));
    }
    if (source.copy) {
        return component.at("componentContent").get<std::string>(); // The name of the copy
    }
    return package::ContentAt(package::AddressOf({source.file, source.inside}));
}

} // namespace instructor::spark
