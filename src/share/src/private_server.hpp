#pragma once

#include <httplib.h>

#include <string>
#include <thread>

namespace instructor::share {

/// What a server on the shop network needs: it runs on a thread of its own, and ends with this object.
struct PrivateServer {
    httplib::Server server;
    std::thread thread;

    /// `mayWrite` lets browsers send something too. Otherwise they can only read.
    explicit PrivateServer(bool mayWrite);
    ~PrivateServer();
    PrivateServer(const PrivateServer&) = delete;
    PrivateServer& operator=(const PrivateServer&) = delete;

    /// Listens on a free port of `host`, and gives that port, or 0 when the network cannot be used.
    [[nodiscard]] int Listen(const std::string& host);
};

/// An access code for the address, which nobody can guess
[[nodiscard]] std::string NewCode();

/// The address with the access code, such as "http://192.168.1.20:50123/k7m2.../"
[[nodiscard]] std::string AddressOf(const std::string& host, int port, const std::string& code);

[[nodiscard]] std::string NotPrivate(const std::string& host);  // Sentences for the user
[[nodiscard]] std::string NotReachable(const std::string& host);

} // namespace instructor::share
