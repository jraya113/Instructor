#include "instructor/assistant/listener.hpp"

#include <httplib.h>

#include <mutex>
#include <thread>
#include <utility>

namespace instructor::assistant {

namespace {

constexpr std::size_t kLargestMessage = 8U * 1024U * 1024U;
constexpr std::size_t kThreads = 4;
constexpr time_t kSeconds = 10; // For a message, which comes from this computer

/// A web page in the user's own browser can also reach this computer. Browsers say from where such a request comes, and
/// the name in Host tells when a page has given its own name to this computer.
bool IsFromWebPage(const httplib::Request& request) {
    const auto host = request.get_header_value("Host");
    const auto name = host.substr(0, host.rfind(':'));
    return request.has_header("Origin") || (name != "127.0.0.1" && name != "localhost");
}

} // namespace

struct Listener::Running {
    httplib::Server server;
    std::mutex oneAtATime;
    std::thread thread;

    ~Running() {
        server.stop();
        if (thread.joinable()) {
            thread.join();
        }
    }
};

Listener::Listener() = default;
Listener::~Listener() = default;

int Listener::Start(const std::string& code, Answer answer) {
    Stop();
    auto running = std::make_unique<Running>();
    auto& server = running->server;
    server.new_task_queue = [] { return new httplib::ThreadPool(kThreads); }; // The server deletes it.
    server.set_payload_max_length(kLargestMessage);
    server.set_read_timeout(kSeconds);
    server.set_write_timeout(kSeconds);
    server.set_keep_alive_max_count(1); // An open connection would hold a thread.
    server.set_pre_routing_handler([wanted = "Bearer " + code](const httplib::Request& request, httplib::Response& response) {
        if (!IsFromWebPage(request) && request.get_header_value("Authorization") == wanted) {
            return httplib::Server::HandlerResponse::Unhandled;
        }
        response.status = httplib::StatusCode::Forbidden_403;
        return httplib::Server::HandlerResponse::Handled;
    });
    server.Post("/mcp", [&oneAtATime = running->oneAtATime, answer = std::move(answer)](const httplib::Request& request, httplib::Response& response) {
        const std::lock_guard lock(oneAtATime);
        const auto text = answer(request.body);
        if (text.empty()) {
            response.status = httplib::StatusCode::Accepted_202;
        } else {
            response.set_content(text, "application/json");
        }
    });
    const int port = server.bind_to_any_port("127.0.0.1");
    if (port <= 0) {
        return 0;
    }
    running->thread = std::thread([&server] { server.listen_after_bind(); });
    server.wait_until_ready();
    running_ = std::move(running);
    return port;
}

void Listener::Stop() {
    running_.reset();
}

} // namespace instructor::assistant
