#pragma once

#include "instructor/core/result.hpp"
#include "instructor/share/browser_note.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace instructor::share {

/// Lets browsers on the shop network read one published folder. Nobody can change anything in it, and it only answers
/// computers with private addresses that know the access code. When the author wants that, operators can send notes.
class Server {
public:
    Server();
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    /// Starts in the background, and gives the address to open, such as "http://192.168.1.20:50123/k7m2.../".
    /// `host` is one of this computer's own IPv4 addresses. Each start makes a new access code. Without `takeNote`, the
    /// server takes nothing from a browser.
    [[nodiscard]] core::Result<std::string> Start(const std::string& host, const std::filesystem::path& folder, TakeNote takeNote = {});
    /// Afterwards, `takeNote` is not called any more.
    void Stop();
    [[nodiscard]] bool IsRunning() const { return running_ != nullptr; }

private:
    struct Running;
    std::unique_ptr<Running> running_;
};

/// True for IPv4 addresses that are not on the internet: those of home and company networks, and of this computer.
[[nodiscard]] bool IsPrivateAddress(std::string_view address);

} // namespace instructor::share
