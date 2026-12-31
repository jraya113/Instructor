#pragma once

#include "instructor/voice/commands.hpp"

#include <string>
#include <string_view>

namespace instructor::voice {

/// Knows whether spoken words are a command or belong to a dictated text.
class Conversation {
public:
    /// The command in this phrase. During dictation, all but "stop dictation" is text to write.
    [[nodiscard]] Command Hear(std::string_view phrase);

    [[nodiscard]] bool IsDictating() const { return isDictating_; }
    /// Back to commands, for example when the microphone is switched off
    void Reset() { isDictating_ = false; }

private:
    bool isDictating_ = false;
};

/// The text with this phrase behind it, and a space between when one is needed
[[nodiscard]] std::string WithPhrase(std::string text, std::string_view phrase);

} // namespace instructor::voice
