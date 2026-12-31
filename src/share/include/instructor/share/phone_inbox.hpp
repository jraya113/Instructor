#pragma once

#include "instructor/core/result.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace instructor::share {

/// A step that the author can choose on the phone
struct PhoneStep {
    std::string id;
    std::string name;
};

/// What the phone shows
struct PhonePage {
    std::string html;             // The page itself, apps/browser/phone/phone.html
    std::string title;            // Of the instruction
    std::vector<PhoneStep> steps; // At least one
    std::string chosen;           // The ID of the step that is chosen at first
};

/// A picture or video that has arrived
struct PhoneFile {
    std::string step; // Its ID
    std::filesystem::path path;
};

/// Takes pictures and videos from the browser of a phone on the shop network. It only answers devices with private
/// addresses that know the access code. They can add files, but cannot read the instruction or change it.
class PhoneInbox {
public:
    /// Called for each file, on a thread of the server.
    using Receive = std::function<void(PhoneFile)>;

    static constexpr std::uint64_t kLargestFile = 500ULL * 1024 * 1024; // As for clips that are imported

    PhoneInbox();
    ~PhoneInbox();
    PhoneInbox(const PhoneInbox&) = delete;
    PhoneInbox& operator=(const PhoneInbox&) = delete;

    /// Starts in the background, and gives the address for the QR code. The files go to `folder`, which must be there.
    /// `host` is one of this computer's own IPv4 addresses. Each start makes a new access code.
    [[nodiscard]] core::Result<std::string> Start(const std::string& host, PhonePage page, const std::filesystem::path& folder, Receive receive);
    /// Afterwards, `receive` is not called any more. A file that is only half there is thrown away.
    /// This takes some seconds when a phone has lost its connection in the middle of a file.
    void Stop();
    [[nodiscard]] bool IsRunning() const { return running_ != nullptr; }

private:
    struct Running;
    std::unique_ptr<Running> running_;
};

} // namespace instructor::share
