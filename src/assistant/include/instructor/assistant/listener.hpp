#pragma once

#include <functional>
#include <memory>
#include <string>

namespace instructor::assistant {

/// Takes messages from programs on this computer, with POST /mcp. Refuses everyone without the code, and web pages.
class Listener {
public:
    /// Gets a message and gives the answer. An empty one means that there is nothing to answer. Runs on another thread,
    /// one call at a time.
    using Answer = std::function<std::string(const std::string& message)>;

    Listener();
    ~Listener();
    Listener(const Listener&) = delete;
    Listener& operator=(const Listener&) = delete;

    /// Listens on a free port, and gives that port, or 0 when that is not possible.
    int Start(const std::string& code, Answer answer);
    /// Waits for the message that is being answered.
    void Stop();
    [[nodiscard]] bool IsRunning() const { return running_ != nullptr; }

private:
    struct Running;
    std::unique_ptr<Running> running_;
};

} // namespace instructor::assistant
