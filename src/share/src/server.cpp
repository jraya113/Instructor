#include "instructor/share/server.hpp"

#include <httplib.h>

#include <array>
#include <charconv>
#include <optional>
#include <random>
#include <system_error>
#include <thread>

namespace instructor::share {

namespace {

constexpr std::size_t kCodeLength = 12; // 60 random bits, which nobody can guess
constexpr std::size_t kThreads = 32;    // Each open connection holds one for a while.
constexpr time_t kSeconds = 10;         // A slower computer does not hold a connection for longer.
constexpr time_t kIdleSeconds = 2;

std::string NewCode() {
    constexpr std::string_view kLetters = "abcdefghijkmnpqrstuvwxyz23456789"; // Without those that look alike
    static_assert(kLetters.size() == 32);
    std::random_device random; // From the operating system, so that it cannot be calculated
    std::string code;
    for (std::size_t i = 0; i < kCodeLength; ++i) {
        code += kLetters[random() % kLetters.size()];
    }
    return code;
}

std::optional<std::array<int, 4>> NumbersOf(std::string_view address) {
    std::array<int, 4> numbers{};
    const char* at = address.data();
    const char* const end = at + address.size();
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        if (i > 0 && (at == end || *at++ != '.')) {
            return std::nullopt;
        }
        const auto [next, error] = std::from_chars(at, end, numbers[i]);
        if (error != std::errc() || numbers[i] < 0 || numbers[i] > 255) {
            return std::nullopt;
        }
        at = next;
    }
    return at == end ? std::optional(numbers) : std::nullopt;
}

} // namespace

bool IsPrivateAddress(std::string_view address) {
    const auto numbers = NumbersOf(address);
    if (!numbers) {
        return false;
    }
    const auto [a, b, c, d] = *numbers;
    return a == 10 || a == 127 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168) || (a == 169 && b == 254);
}

struct Server::Running {
    httplib::Server server;
    std::thread thread;

    ~Running() {
        server.stop();
        if (thread.joinable()) {
            thread.join();
        }
    }
};

Server::Server() = default;
Server::~Server() = default;

core::Result<std::string> Server::Start(const std::string& host, const std::filesystem::path& folder) {
    using Out = core::Result<std::string>;
    Stop();
    if (!IsPrivateAddress(host)) {
        return Out::Failure("Instructions are only shared on a private network, and " + host + " is not an address of one.");
    }
    auto running = std::make_unique<Running>();
    auto& server = running->server;
    server.new_task_queue = [] { return new httplib::ThreadPool(kThreads); }; // The server deletes it.
    server.set_payload_max_length(0);
    server.set_read_timeout(kSeconds);
    server.set_write_timeout(kSeconds);
    server.set_keep_alive_timeout(kIdleSeconds);
    server.set_default_headers({{"X-Content-Type-Options", "nosniff"}, {"Referrer-Policy", "no-referrer"}, {"Cache-Control", "no-cache"}});
    server.set_pre_routing_handler([](const httplib::Request& request, httplib::Response& response) {
        const bool isReading = request.method == "GET" || request.method == "HEAD";
        if (isReading && IsPrivateAddress(request.remote_addr)) {
            return httplib::Server::HandlerResponse::Unhandled;
        }
        response.status = isReading ? httplib::StatusCode::Forbidden_403 : httplib::StatusCode::MethodNotAllowed_405;
        return httplib::Server::HandlerResponse::Handled;
    });

    // The code is part of the address, so the page needs no login, and its own files are found with the same code.
    const std::string place = "/" + NewCode();
    const auto path = folder.u8string();
    if (!server.set_mount_point(place, std::string(path.begin(), path.end()))) {
        return Out::Failure("The published folder is not there any more.");
    }
    const int port = server.bind_to_any_port(host);
    if (port <= 0) {
        return Out::Failure("The network with the address " + host + " cannot be used. It may be disconnected.");
    }
    running->thread = std::thread([&server] { server.listen_after_bind(); });
    server.wait_until_ready();
    running_ = std::move(running);
    return Out::Success("http://" + host + ":" + std::to_string(port) + place + "/");
}

void Server::Stop() {
    running_.reset();
}

} // namespace instructor::share
