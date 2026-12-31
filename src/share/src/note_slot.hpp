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
    explicit NoteSlot(NoteKeeper keeper) : keeper_(std::move(keeper)) {}

    /// False when the author wants no notes.
    [[nodiscard]] bool IsOpen() const { return static_cast<bool>(keeper_.take); }

    /// GET tells the page that it can send notes, and what became of those with the `ids` it asks for. POST takes one.
    void Answer(httplib::Server& server, const std::string& path);

private:
    void Tell(const httplib::Request& request, httplib::Response& response) const;
    void Take(const httplib::Request& request, httplib::Response& response);
    /// Gives why this device cannot send another note now, or nothing.
    [[nodiscard]] std::string WhyNotNow(const std::string& device);

    NoteKeeper keeper_;
    std::mutex mutex_; // For the two below
    std::map<std::string, std::deque<std::chrono::steady_clock::time_point>> latest_; // By the address of the device
    int count_ = 0;
};

} // namespace instructor::share
