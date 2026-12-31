#pragma once

#include "instructor/share/browser_note.hpp"

#include <httplib.h>

#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <utility>

namespace instructor::share {

/// The one place where the server for a shared instruction takes something: notes of operators, of limited size and number.
/// A note is one line of JSON, and after it the bytes of the picture. docs/feedback.md describes it.
class NoteSlot {
public:
    explicit NoteSlot(TakeNote takeNote) : takeNote_(std::move(takeNote)) {}

    /// False when the author wants no notes.
    [[nodiscard]] bool IsOpen() const { return static_cast<bool>(takeNote_); }

    /// GET tells the page that it can send notes, and POST takes one.
    void Answer(httplib::Server& server, const std::string& path);

private:
    void Take(const httplib::Request& request, httplib::Response& response);
    /// Gives why this device cannot send another note now, or nothing.
    [[nodiscard]] std::string WhyNotNow(const std::string& device);

    TakeNote takeNote_;
    std::mutex mutex_; // For the two below
    std::map<std::string, std::deque<std::chrono::steady_clock::time_point>> latest_; // By the address of the device
    int count_ = 0;
};

} // namespace instructor::share
