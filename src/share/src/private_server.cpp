#include "private_server.hpp"

#include "instructor/share/server.hpp"

#include <array>
#include <charconv>
#include <optional>
#include <random>
#include <string_view>
#include <system_error>

namespace instructor::share {

namespace {

constexpr std::size_t kCodeLength = 12; // 60 random bits, which nobody can guess
constexpr std::size_t kThreads = 32;    // Each open connection holds one for a while.
constexpr time_t kSeconds = 10;         // A slower computer does not hold a connection for longer.
constexpr time_t kIdleSeconds = 2;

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

PrivateServer::PrivateServer(bool mayWrite) {
    server.new_task_queue = [] { return new httplib::ThreadPool(kThreads); }; // The server deletes it.
    server.set_payload_max_length(0);
    server.set_read_timeout(kSeconds);
    server.set_write_timeout(kSeconds);
    server.set_keep_alive_timeout(kIdleSeconds);
    server.set_default_headers({{"X-Content-Type-Options", "nosniff"}, {"Referrer-Policy", "no-referrer"}, {"Cache-Control", "no-cache"}});
    server.set_pre_routing_handler([mayWrite](const httplib::Request& request, httplib::Response& response) {
        const bool isAllowed = request.method == "GET" || request.method == "HEAD" || (mayWrite && request.method == "POST");
        if (isAllowed && IsPrivateAddress(request.remote_addr)) {
            return httplib::Server::HandlerResponse::Unhandled;
        }
        response.status = isAllowed ? httplib::StatusCode::Forbidden_403 : httplib::StatusCode::MethodNotAllowed_405;
        return httplib::Server::HandlerResponse::Handled;
    });
}

PrivateServer::~PrivateServer() {
    server.stop();
    if (thread.joinable()) {
        thread.join();
    }
}

int PrivateServer::Listen(const std::string& host) {
    const int port = server.bind_to_any_port(host);
    if (port <= 0) {
        return 0;
    }
    thread = std::thread([this] { server.listen_after_bind(); });
    server.wait_until_ready();
    return port;
}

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

std::string AddressOf(const std::string& host, int port, const std::string& code) {
    return "http://" + host + ":" + std::to_string(port) + "/" + code + "/";
}

std::string NotPrivate(const std::string& host) {
    return "Instructions are only shared on a private network, and " + host + " is not an address of one.";
}

std::string NotReachable(const std::string& host) {
    return "The network with the address " + host + " cannot be used. It may be disconnected.";
}

} // namespace instructor::share
