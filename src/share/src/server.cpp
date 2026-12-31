#include "instructor/share/server.hpp"

#include "note_slot.hpp"
#include "private_server.hpp"

#include <utility>

namespace instructor::share {

struct Server::Running {
    NoteSlot notes;
    PrivateServer web; // Last, so that it ends before the rest goes away

    explicit Running(TakeNote takeNote) : notes(std::move(takeNote)), web(notes.IsOpen()) {}
};

Server::Server() = default;
Server::~Server() = default;

core::Result<std::string> Server::Start(const std::string& host, const std::filesystem::path& folder, TakeNote takeNote) {
    using Out = core::Result<std::string>;
    Stop();
    if (!IsPrivateAddress(host)) {
        return Out::Failure(NotPrivate(host));
    }
    auto running = std::make_unique<Running>(std::move(takeNote));

    // The code is part of the address, so the page needs no login, and its own files are found with the same code.
    const std::string code = NewCode();
    const auto path = folder.u8string();
    if (!running->web.server.set_mount_point("/" + code, std::string(path.begin(), path.end()))) {
        return Out::Failure("The published folder is not there any more.");
    }
    if (running->notes.IsOpen()) {
        running->notes.Answer(running->web.server, "/" + code + "/notes");
    }
    const int port = running->web.Listen(host);
    if (port == 0) {
        return Out::Failure(NotReachable(host));
    }
    running_ = std::move(running);
    return Out::Success(AddressOf(host, port, code));
}

void Server::Stop() {
    running_.reset();
}

} // namespace instructor::share
