#include "instructor/share/phone_inbox.hpp"

#include "instructor/media/media_type.hpp"
#include "instructor/share/server.hpp"
#include "private_server.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <fstream>
#include <system_error>
#include <utility>

namespace instructor::share {

namespace {

namespace fs = std::filesystem;
using httplib::StatusCode;

/// The page may load nothing from elsewhere, and send only to this server. "blob:" is a picture on the phone itself.
constexpr auto kPolicy = "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src blob:; connect-src 'self'";

/// The phone shows this text beside the file.
void Refuse(httplib::Response& response, int status, const char* why) {
    response.status = status;
    response.set_content(why, "text/plain; charset=utf-8");
}

/// What the script of the page asks for
std::string SetupOf(const PhonePage& page) {
    auto steps = nlohmann::json::array();
    for (const auto& step : page.steps) {
        steps.push_back({{"id", step.id}, {"name", step.name}});
    }
    const nlohmann::json setup{{"title", page.title}, {"steps", steps}, {"chosen", page.chosen}, {"largestFile", PhoneInbox::kLargestFile}};
    return setup.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

} // namespace

struct PhoneInbox::Running {
    PhonePage page;
    fs::path folder;
    Receive receive;
    std::atomic<bool> isEnding = false;
    std::atomic<int> count = 0;
    PrivateServer web{true}; // Last, so that it ends before the rest goes away

    ~Running() { isEnding = true; }

    void Answer(const std::string& code);
    void Take(const httplib::Request& request, httplib::Response& response, const httplib::ContentReader& read);
    /// False when the file did not arrive completely. `start` gets its first bytes, which tell what it is.
    [[nodiscard]] bool Write(const fs::path& path, const httplib::ContentReader& read, std::string& start);
};

void PhoneInbox::Running::Answer(const std::string& code) {
    const std::string place = "/" + code + "/";
    web.server.set_payload_max_length(static_cast<std::size_t>(kLargestFile));
    web.server.Get(place, [this](const httplib::Request&, httplib::Response& response) {
        response.set_header("Content-Security-Policy", kPolicy);
        response.set_content(page.html, "text/html; charset=utf-8");
    });
    web.server.Get(place + "setup.json", [setup = SetupOf(page)](const httplib::Request&, httplib::Response& response) {
        response.set_content(setup, "application/json");
    });
    web.server.Post(place + "files", [this](const httplib::Request& request, httplib::Response& response, const httplib::ContentReader& read) {
        Take(request, response, read);
    });
}

bool PhoneInbox::Running::Write(const fs::path& path, const httplib::ContentReader& read, std::string& start) {
    std::ofstream out(path, std::ios::binary);
    std::uint64_t size = 0;
    const bool isWhole = read([&](const char* data, std::size_t length) {
        size += length;
        if (start.size() < media::kStartOfFile) {
            start.append(data, std::min(length, media::kStartOfFile - start.size()));
        }
        out.write(data, static_cast<std::streamsize>(length));
        return out.good() && size <= kLargestFile && !isEnding;
    });
    out.close();
    return isWhole && out.good() && size > 0;
}

void PhoneInbox::Running::Take(const httplib::Request& request, httplib::Response& response, const httplib::ContentReader& read) {
    const auto step = request.get_param_value("step");
    if (std::ranges::find(page.steps, step, &PhoneStep::id) == page.steps.end()) {
        Refuse(response, StatusCode::BadRequest_400, "This step is not there any more. Scan the code again.");
        return;
    }
    const std::string number = std::to_string(++count);
    const fs::path arriving = folder / ("arriving-" + number);
    std::error_code ignored;
    std::string start;
    if (request.is_multipart_form_data() || !Write(arriving, read, start)) {
        fs::remove(arriving, ignored);
        Refuse(response, StatusCode::BadRequest_400, "The file did not arrive completely.");
        return;
    }
    const auto type = media::TypeOf(start);
    const bool isPicture = type && type->kind == core::MediaKind::Picture;
    if (!isPicture && (!type || type->kind != core::MediaKind::Video)) {
        fs::remove(arriving, ignored);
        Refuse(response, StatusCode::UnsupportedMediaType_415, "Author cannot show this kind of file.");
        return;
    }
    const fs::path path = folder / ((isPicture ? "photo-" : "video-") + number + std::string(type->ending));
    std::error_code problem;
    fs::rename(arriving, path, problem);
    if (problem) {
        Refuse(response, StatusCode::InternalServerError_500, "Author could not keep the file.");
        return;
    }
    receive({step, path});
}

PhoneInbox::PhoneInbox() = default;
PhoneInbox::~PhoneInbox() = default;

core::Result<std::string> PhoneInbox::Start(const std::string& host, PhonePage page, const fs::path& folder, Receive receive) {
    using Out = core::Result<std::string>;
    Stop();
    if (!IsPrivateAddress(host)) {
        return Out::Failure(NotPrivate(host));
    }
    auto running = std::make_unique<Running>();
    running->page = std::move(page);
    running->folder = folder;
    running->receive = std::move(receive);
    const std::string code = NewCode();
    running->Answer(code);
    const int port = running->web.Listen(host);
    if (port == 0) {
        return Out::Failure(NotReachable(host));
    }
    running_ = std::move(running);
    return Out::Success(AddressOf(host, port, code));
}

void PhoneInbox::Stop() {
    running_.reset();
}

} // namespace instructor::share
