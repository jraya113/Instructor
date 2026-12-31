#include "note_slot.hpp"

#include "instructor/media/media_type.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace instructor::share {

namespace {

using httplib::StatusCode;

// feedback.js makes a picture of 1600 pixels at most, which has some hundred kilobytes.
constexpr std::size_t kLargest = 2 * 1024 * 1024; // Of a whole note, in bytes
constexpr std::size_t kLongestLine = 32 * 1024;
constexpr std::size_t kLongestText = 8 * 1024;
constexpr std::size_t kLongestName = 400; // Also of a tool and the like
constexpr std::size_t kMostThings = 50;
constexpr std::size_t kLongestQuestion = 4096; // The IDs in one address
constexpr std::size_t kPerMinute = 10; // From one device
constexpr int kMost = 300;             // While an instruction is shared
constexpr const char* kType = "application/octet-stream"; // Pages from elsewhere cannot send this without asking first.

/// The operator reads this text.
void Refuse(httplib::Response& response, int status, const std::string& why) {
    response.status = status;
    response.set_content(why, "text/plain; charset=utf-8");
}

std::string TextIn(const nlohmann::json& j, const char* name, std::size_t longest) {
    auto text = j.at(name).get<std::string>();
    if (text.size() > longest) {
        throw std::length_error(name);
    }
    return text;
}

/// Nothing when it is not a note.
std::optional<BrowserNote> NoteIn(std::string_view body) {
    const auto end = body.find('\n');
    if (end == std::string_view::npos || end > kLongestLine) {
        return std::nullopt;
    }
    try {
        const auto j = nlohmann::json::parse(body.substr(0, end));
        BrowserNote note;
        note.kind = TextIn(j, "kind", kLongestName);
        note.text = TextIn(j, "text", kLongestText);
        note.name = TextIn(j, "name", kLongestName);
        note.step = TextIn(j, "step", kLongestName);
        note.station = TextIn(j, "station", kLongestName);
        note.place = TextIn(j, "place", kLongestName);
        note.about = j.at("about").get<std::vector<std::string>>();
        const bool isLong = std::ranges::any_of(note.about, [](const auto& each) { return each.size() > kLongestName; });
        note.picture = body.substr(end + 1);
        const auto type = media::TypeOf(note.picture);
        if (note.about.size() > kMostThings || isLong || (!note.picture.empty() && (!type || type->ending != ".jpg"))) {
            return std::nullopt;
        }
        return note;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

} // namespace

void NoteSlot::Answer(httplib::Server& server, const std::string& path) {
    server.set_payload_max_length(kLargest);
    server.Get(path, [this](const httplib::Request& request, httplib::Response& response) { Tell(request, response); });
    server.Post(path, [this](const httplib::Request& request, httplib::Response& response) { Take(request, response); });
}

void NoteSlot::Tell(const httplib::Request& request, httplib::Response& response) const {
    std::vector<std::string> ids;
    const auto wanted = request.get_param_value("ids");
    if (!wanted.empty() && wanted.size() <= kLongestQuestion) {
        std::istringstream parts(wanted);
        for (std::string id; std::getline(parts, id, '.');) {
            ids.push_back(id);
        }
    }
    auto notes = nlohmann::json::array();
    for (const auto& each : ids.empty() ? std::vector<NoteState>() : keeper_.find(ids)) {
        notes.push_back({{"id", each.id}, {"kind", each.kind}, {"text", each.text}, {"about", each.about}, {"step", each.step}, {"state", each.state}, {"answer", each.answer}});
    }
    const nlohmann::json all{{"takesNotes", true}, {"notes", notes}};
    response.set_content(all.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
}

std::string NoteSlot::WhyNotNow(const std::string& device) {
    const std::scoped_lock lock(mutex_);
    if (count_ >= kMost) {
        return "Too many notes have arrived. Tell the author to share the instruction again.";
    }
    const auto now = std::chrono::steady_clock::now();
    auto& latest = latest_[device];
    while (!latest.empty() && now - latest.front() > std::chrono::minutes(1)) {
        latest.pop_front();
    }
    if (latest.size() >= kPerMinute) {
        return "This device has sent many notes. Wait a minute, and send it again.";
    }
    latest.push_back(now);
    ++count_;
    return {};
}

void NoteSlot::Take(const httplib::Request& request, httplib::Response& response) {
    const auto note = request.get_header_value("Content-Type") == kType ? NoteIn(request.body) : std::nullopt;
    if (!note) {
        Refuse(response, StatusCode::BadRequest_400, "The note did not arrive whole. Send it again.");
        return;
    }
    if (const auto why = WhyNotNow(request.remote_addr); !why.empty()) {
        Refuse(response, StatusCode::TooManyRequests_429, why);
        return;
    }
    const auto taken = keeper_.take(*note);
    if (!taken) {
        Refuse(response, StatusCode::ServiceUnavailable_503, taken.error);
        return;
    }
    response.set_content(nlohmann::json{{"id", taken.value}}.dump(), "application/json");
}

} // namespace instructor::share
