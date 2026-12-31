#include "instructor/voice/conversation.hpp"

namespace instructor::voice {

Command Conversation::Hear(std::string_view phrase) {
    Command command = ParseSpeech(phrase);
    if (!isDictating_) {
        isDictating_ = command.action == Action::StartDictation;
        return command;
    }
    if (command.action == Action::StopDictation || command.action == Action::StopListening) {
        isDictating_ = false;
        return command;
    }
    const auto from = phrase.find_first_not_of(' ');
    if (from == std::string_view::npos) {
        return {};
    }
    return {Action::Write, std::string(phrase.substr(from, phrase.find_last_not_of(' ') - from + 1))};
}

std::string WithPhrase(std::string text, std::string_view phrase) {
    if (!text.empty() && !phrase.empty() && text.back() != ' ' && text.back() != '\n') {
        text += ' ';
    }
    return text.append(phrase);
}

} // namespace instructor::voice
