#include "instructor/feedback/feedback.hpp"

#include "instructor/checklists/files.hpp"
#include "spark3d/package/package.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <stdexcept>
#include <utility>

namespace instructor::feedback {

namespace {

using nlohmann::json;

// The name of the program when the format was made. It stays, so that older and newer versions read each other's files.
constexpr const char* kNoteFormat = "Instructor note";
constexpr const char* kAnswerFormat = "Instructor answer";
constexpr int kVersion = 1;

// These names are in saved files. Add new ones, but never change one.
constexpr std::array kKinds{std::pair{Kind::Wrong, "wrong"}, std::pair{Kind::Order, "order"}, std::pair{Kind::Tool, "tool"},
                            std::pair{Kind::Fastener, "fastener"}, std::pair{Kind::Part, "part"}, std::pair{Kind::Unclear, "unclear"},
                            std::pair{Kind::Idea, "idea"}};
constexpr std::array kStates{std::pair{State::Open, "open"}, std::pair{State::Done, "done"}, std::pair{State::Declined, "declined"}};

template <typename Value, std::size_t Count>
const char* NameOf(const std::array<std::pair<Value, const char*>, Count>& names, Value value) {
    for (const auto& [each, name] : names) {
        if (each == value) {
            return name;
        }
    }
    throw std::logic_error("A value has no name");
}

template <typename Value, std::size_t Count>
Value ValueOf(const std::array<std::pair<Value, const char*>, Count>& names, const std::string& text) {
    for (const auto& [value, name] : names) {
        if (text == name) {
            return value;
        }
    }
    throw std::runtime_error("Unknown name: " + text);
}

checklists::Moment MomentIn(const json& j) {
    const auto written = checklists::MomentFrom(j.at("written").get<std::string>());
    if (!written) {
        throw std::runtime_error("Not a time");
    }
    return *written;
}

std::string SafeIdIn(const json& j, const char* name) {
    auto id = j.at(name).get<std::string>();
    if (!checklists::IsSafeId(id)) { // It becomes the name of a file.
        throw std::runtime_error("Not a safe ID");
    }
    return id;
}

/// Reads what both kinds of files have in common, and leaves the rest to `fill`. `what` begins the sentences for the user.
template <typename Entry, typename Fill>
core::Result<Entry> Read(std::string_view text, const char* format, const std::string& what, Fill fill) {
    using Out = core::Result<Entry>;
    try {
        const json j = spark3d::package::IsTooDeep(text) ? json() : json::parse(text);
        if (j.at("format") != format) {
            return Out::Failure(what + " is not from Spark Assembler.");
        }
        if (j.at("version").get<int>() > kVersion) {
            return Out::Failure(what + " was saved by a newer version of Spark Assembler.");
        }
        Entry entry;
        entry.id = SafeIdIn(j, "id");
        entry.text = j.at("text").get<std::string>();
        entry.name = j.at("name").get<std::string>();
        entry.written = MomentIn(j);
        fill(entry, j);
        return Out::Success(std::move(entry));
    } catch (const std::exception&) {
        return Out::Failure(what + " is damaged.");
    }
}

} // namespace

std::string_view NameOfKind(Kind kind) { return NameOf(kKinds, kind); }

std::string_view NameOfState(State state) { return NameOf(kStates, state); }

std::optional<Kind> KindNamed(std::string_view name) {
    for (const auto& [kind, each] : kKinds) {
        if (name == each) {
            return kind;
        }
    }
    return std::nullopt;
}

std::string ToJson(const Note& note) {
    return json{{"format", kNoteFormat},
                {"version", kVersion},
                {"id", note.id},
                {"kind", NameOf(kKinds, note.kind)},
                {"text", note.text},
                {"about", note.about},
                {"name", note.name},
                {"instruction", note.instruction},
                {"step", note.step},
                {"stepTitle", note.stepTitle},
                {"stepNumber", note.stepNumber},
                {"place", note.place},
                {"picture", note.hasPicture},
                {"written", ToText(note.written)}}
        .dump(1);
}

std::string ToJson(const Answer& answer) {
    return json{{"format", kAnswerFormat},
                {"version", kVersion},
                {"id", answer.id},
                {"note", answer.note},
                {"state", NameOf(kStates, answer.state)},
                {"text", answer.text},
                {"name", answer.name},
                {"written", ToText(answer.written)}}
        .dump(1);
}

core::Result<Note> NoteFromJson(std::string_view text) {
    return Read<Note>(text, kNoteFormat, "The note", [](Note& note, const json& j) {
        note.kind = ValueOf(kKinds, j.at("kind").get<std::string>());
        note.about = j.at("about").get<std::vector<std::string>>();
        note.instruction = j.at("instruction").get<std::string>();
        note.step = j.at("step").get<std::string>();
        note.stepTitle = j.at("stepTitle").get<std::string>();
        note.stepNumber = j.at("stepNumber").get<int>();
        note.place = j.at("place").get<std::string>();
        note.hasPicture = j.at("picture").get<bool>();
    });
}

core::Result<Answer> AnswerFromJson(std::string_view text) {
    return Read<Answer>(text, kAnswerFormat, "The answer", [](Answer& answer, const json& j) {
        answer.note = SafeIdIn(j, "note");
        answer.state = ValueOf(kStates, j.at("state").get<std::string>());
    });
}

} // namespace instructor::feedback
