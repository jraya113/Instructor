#include "instructor/voice/commands.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <optional>
#include <span>
#include <utility>

namespace instructor::voice {

namespace {

struct Word {
    std::string text;    // In small letters
    std::size_t end = 0; // Where it ends in the phrase
};

bool IsLetter(char c) { // Also the bytes of letters outside of ASCII
    const auto byte = static_cast<unsigned char>(c);
    return byte >= 0x80 || std::isalnum(byte) != 0 || c == '\'';
}

std::vector<Word> WordsOf(std::string_view phrase) {
    std::vector<Word> words;
    bool isInWord = false;
    for (std::size_t i = 0; i < phrase.size(); ++i) {
        if (!IsLetter(phrase[i])) {
            isInWord = false;
            continue;
        }
        if (!isInWord) {
            words.emplace_back();
            isInWord = true;
        }
        words.back().text += static_cast<char>(std::tolower(static_cast<unsigned char>(phrase[i])));
        words.back().end = i + 1;
    }
    return words;
}

template <std::size_t N>
bool IsOneOf(std::string_view word, const std::array<std::string_view, N>& all) {
    return std::ranges::find(all, word) != all.end();
}

/// Without words like "please", which change nothing
std::span<const Word> WithoutFiller(std::span<const Word> words) {
    constexpr std::array<std::string_view, 9> kBefore{"please", "ok", "okay", "now", "hey", "and", "um", "uh", "so"};
    constexpr std::array<std::string_view, 3> kAfter{"please", "now", "thanks"};
    while (!words.empty() && IsOneOf(words.front().text, kBefore)) {
        words = words.subspan(1);
    }
    while (!words.empty() && IsOneOf(words.back().text, kAfter)) {
        words = words.first(words.size() - 1);
    }
    return words;
}

/// The words with spaces between, without articles
std::string Joined(std::span<const Word> words) {
    constexpr std::array<std::string_view, 3> kArticles{"a", "an", "the"};
    std::string all;
    for (const auto& word : words) {
        if (!IsOneOf(word.text, kArticles)) {
            all += (all.empty() ? "" : " ") + word.text;
        }
    }
    return all;
}

const std::map<std::string, Action, std::less<>>& WholePhrases() {
    static const std::map<std::string, Action, std::less<>> kPhrases{
        {"next", Action::NextStep},
        {"next step", Action::NextStep},
        {"go to next step", Action::NextStep},
        {"go on", Action::NextStep},
        {"continue", Action::NextStep},
        {"previous", Action::PreviousStep},
        {"previous step", Action::PreviousStep},
        {"go to previous step", Action::PreviousStep},
        {"back", Action::PreviousStep},
        {"go back", Action::PreviousStep},
        {"one step back", Action::PreviousStep},
        {"first step", Action::FirstStep},
        {"go to first step", Action::FirstStep},
        {"start over", Action::FirstStep},
        {"last step", Action::LastStep},
        {"go to last step", Action::LastStep},
        {"play", Action::PlayStep},
        {"play step", Action::PlayStep},
        {"show me", Action::PlayStep},
        {"repeat", Action::PlayStep},
        {"play again", Action::PlayStep},
        {"stop", Action::Stop},
        {"pause", Action::Stop},
        {"whole model", Action::WholeModel},
        {"show whole model", Action::WholeModel},
        {"fit view", Action::WholeModel},
        {"show all", Action::WholeModel},
        {"zoom in", Action::ZoomIn},
        {"closer", Action::ZoomIn},
        {"bigger", Action::ZoomIn},
        {"zoom out", Action::ZoomOut},
        {"smaller", Action::ZoomOut},
        {"turn left", Action::TurnLeft},
        {"turn right", Action::TurnRight},
        {"turn up", Action::TurnUp},
        {"turn down", Action::TurnDown},
        {"help", Action::Help},
        {"what can i say", Action::Help},
        {"stop listening", Action::StopListening},
        {"microphone off", Action::StopListening},
        {"tools", Action::ShowTools},
        {"show tools", Action::ShowTools},
        {"which tools", Action::ShowTools},
        {"instruction", Action::ShowInstruction},
        {"instructions", Action::ShowInstruction},
        {"show instruction", Action::ShowInstruction},
        {"show instructions", Action::ShowInstruction},
        {"drawing", Action::ShowDrawing},
        {"show drawing", Action::ShowDrawing},
        {"show drawings", Action::ShowDrawing},
        {"close", Action::ClosePanel},
        {"hide", Action::ClosePanel},
        {"check done", Action::CheckDone},
        {"checked", Action::CheckDone},
        {"check is done", Action::CheckDone},
        {"add step", Action::AddStep},
        {"new step", Action::AddStep},
        {"add new step", Action::AddStep},
        {"start dictation", Action::StartDictation},
        {"dictate", Action::StartDictation},
        {"take dictation", Action::StartDictation},
        {"stop dictation", Action::StopDictation},
        {"end dictation", Action::StopDictation},
        {"end of dictation", Action::StopDictation},
        {"save", Action::Save},
        {"save project", Action::Save},
    };
    return kPhrases;
}

struct Opening {
    std::string_view words; // Without articles
    Action action;
};

// The longer one first when two begin in the same way.
constexpr std::array kOpenings{
    Opening{"add new step called", Action::AddStep},
    Opening{"add step called", Action::AddStep},
    Opening{"add step named", Action::AddStep},
    Opening{"new step called", Action::AddStep},
    Opening{"new step named", Action::AddStep},
    Opening{"add new step", Action::AddStep},
    Opening{"add step", Action::AddStep},
    Opening{"new step", Action::AddStep},
    Opening{"set title to", Action::SetTitle},
    Opening{"change title to", Action::SetTitle},
    Opening{"call this step", Action::SetTitle},
    Opening{"title", Action::SetTitle},
    Opening{"add tool called", Action::AddTool},
    Opening{"add tool", Action::AddTool},
    Opening{"add warning that", Action::AddWarning},
    Opening{"add warning", Action::AddWarning},
    Opening{"add caution", Action::AddCaution},
    Opening{"add check that", Action::AddCheck},
    Opening{"add check", Action::AddCheck},
    Opening{"add note that", Action::AddInfo},
    Opening{"add note", Action::AddInfo},
    Opening{"add information", Action::AddInfo},
    Opening{"write", Action::Write},
    Opening{"type", Action::Write},
};

std::string Trimmed(std::string_view text, std::string_view unwanted) {
    const auto from = text.find_first_not_of(unwanted);
    return from == std::string_view::npos ? std::string() : std::string(text.substr(from, text.find_last_not_of(unwanted) - from + 1));
}

/// Large first letter, and no space or comma before it
std::string AsText(std::string_view rest) {
    const auto from = rest.find_first_not_of(" ,:;.-");
    std::string text = from == std::string_view::npos ? std::string() : Trimmed(rest.substr(from), " ");
    if (!text.empty()) {
        text.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(text.front())));
    }
    return text;
}

/// Without the full stop that the recognizer puts behind each phrase
std::string AsName(std::string_view rest) {
    return Trimmed(AsText(rest), " .,;:!?");
}

/// "25 newton meters" as "25 Nm"
std::string ShortUnits(std::string text) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 9> kUnits{{{"newton metres", "Nm"},
                                                                                   {"newton meters", "Nm"},
                                                                                   {"newton-meters", "Nm"},
                                                                                   {"newton meter", "Nm"},
                                                                                   {"foot pounds", "ft lb"},
                                                                                   {"millimetres", "mm"},
                                                                                   {"millimeters", "mm"},
                                                                                   {"millimeter", "mm"},
                                                                                   {"degrees", "°"}}};
    std::string small = text;
    std::ranges::transform(small, small.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    for (const auto& [long_, short_] : kUnits) {
        if (const auto at = small.find(long_); at != std::string::npos) {
            text.replace(at, long_.size(), short_);
            break;
        }
    }
    return text;
}

/// "Torque wrench, 25 newton meters" and "torque wrench set to 25 Nm" have a name and a setting.
Command AsTool(std::string_view rest) {
    const std::string all = AsName(rest);
    for (const std::string_view between : {" set to ", " at ", ", "}) {
        const auto at = all.find(between);
        const auto setting = at == std::string::npos ? std::string_view() : std::string_view(all).substr(at + between.size());
        // A name can have a comma too. A setting has a number.
        if (std::ranges::any_of(setting, [](char c) { return c >= '0' && c <= '9'; })) {
            return {Action::AddTool, AsName(std::string_view(all).substr(0, at)), ShortUnits(Trimmed(setting, " ,"))};
        }
    }
    return {Action::AddTool, all};
}

/// Where the text after the opening begins. Nothing when the phrase begins in another way.
std::optional<std::size_t> EndOf(std::string_view opening, std::span<const Word> words) {
    for (std::size_t count = 1; count <= words.size(); ++count) {
        const std::string begun = Joined(words.first(count));
        if (begun == opening) {
            return words[count - 1].end;
        }
        if (!opening.starts_with(begun)) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

/// Up to 999, as digits or in words. Nothing when there is anything else.
std::optional<int> NumberOf(std::span<const Word> words) {
    static const std::map<std::string, int, std::less<>> kSmall{
        {"one", 1},        {"two", 2},        {"to", 2},         {"too", 2},      {"three", 3},     {"four", 4},      {"for", 4},
        {"five", 5},       {"six", 6},        {"seven", 7},      {"eight", 8},    {"nine", 9},      {"ten", 10},      {"eleven", 11},
        {"twelve", 12},    {"thirteen", 13},  {"fourteen", 14},  {"fifteen", 15}, {"sixteen", 16},  {"seventeen", 17}, {"eighteen", 18},
        {"nineteen", 19},  {"twenty", 20},    {"thirty", 30},    {"forty", 40},   {"fifty", 50},    {"sixty", 60},    {"seventy", 70},
        {"eighty", 80},    {"ninety", 90}};
    if (words.empty() || words.size() > 2) {
        return std::nullopt;
    }
    const auto& first = words.front().text;
    if (words.size() == 1 && first.size() <= 3 && std::ranges::all_of(first, [](char c) { return c >= '0' && c <= '9'; })) {
        const int number = std::stoi(first);
        return number > 0 ? std::optional(number) : std::nullopt;
    }
    const auto tens = kSmall.find(first);
    if (tens == kSmall.end()) {
        return std::nullopt;
    }
    if (words.size() == 1) {
        return tens->second;
    }
    const auto ones = kSmall.find(words[1].text);
    const bool isPair = ones != kSmall.end() && tens->second >= 20 && ones->second < 10;
    return isPair ? std::optional(tens->second + ones->second) : std::nullopt;
}

} // namespace

Command ParseSpeech(std::string_view phrase) {
    const auto all = WordsOf(phrase);
    const auto words = WithoutFiller(all);
    if (words.empty()) {
        return {};
    }
    if (const auto known = WholePhrases().find(Joined(words)); known != WholePhrases().end()) {
        return {known->second};
    }
    for (const std::string_view opening : {"go to step", "show step", "step", "go to step number", "step number"}) {
        if (const auto end = EndOf(opening, words)) {
            const auto after = std::ranges::find_if(words, [&](const auto& word) { return word.end > *end; });
            if (const auto number = NumberOf(words.subspan(static_cast<std::size_t>(after - words.begin())))) {
                return {Action::GoToStep, {}, {}, *number};
            }
        }
    }
    for (const auto& [opening, action] : kOpenings) {
        const auto end = EndOf(opening, words);
        if (!end) {
            continue;
        }
        const auto rest = phrase.substr(*end);
        if (AsName(rest).empty()) {
            return {}; // "Add a warning" without one
        }
        switch (action) {
        case Action::AddTool: return AsTool(rest);
        case Action::AddStep:
        case Action::SetTitle: return {action, AsName(rest)};
        default: return {action, AsText(rest)};
        }
    }
    return {};
}

std::vector<std::string> Examples(App app) {
    std::vector<std::string> all{"Next step",   "Go back",  "Go to step 5", "Play step",      "Stop",
                                 "Whole model", "Zoom in",  "Turn left",    "What can I say", "Stop listening"};
    const std::vector<std::string> more = app == App::Operator
                                              ? std::vector<std::string>{"Show tools", "Show instruction", "Show drawing", "Close", "Check done"}
                                              : std::vector<std::string>{"Add a step called Mount the block",
                                                                         "Set the title to Fasten the block",
                                                                         "Add tool torque wrench, 25 newton meters",
                                                                         "Add a warning: The edges are sharp",
                                                                         "Add a check: Both screws are tight",
                                                                         "Write Turn in both screws by hand",
                                                                         "Start dictation",
                                                                         "Stop dictation",
                                                                         "Save"};
    all.insert(all.end(), more.begin(), more.end());
    return all;
}

std::string Hint(App app) {
    std::string hint;
    for (const auto& example : Examples(app)) {
        hint += example + ". ";
    }
    return hint;
}

} // namespace instructor::voice
