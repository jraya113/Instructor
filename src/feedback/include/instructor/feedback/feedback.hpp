#pragma once

#include "instructor/checklists/calendar.hpp"
#include "instructor/core/result.hpp"

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Notes from operators to the author of an instruction, and the answers. They are files in the shop folder.
// docs/feedback.md has the design.
namespace instructor::feedback {

/// What the operator says is the matter
enum class Kind {
    Wrong,    // Something else, or several things
    Order,    // Out of sequence
    Tool,     // The wrong tool
    Fastener, // The wrong screw, nut or the like
    Part,     // The wrong part
    Unclear,  // Hard to understand
    Idea,     // Works, but could be better
};

/// The name of a kind in files, in the browser viewer and in QML, such as "fastener"
[[nodiscard]] std::string_view NameOfKind(Kind kind);
[[nodiscard]] std::optional<Kind> KindNamed(std::string_view name);

/// Written by an operator, and never changed afterwards. It says by itself what it is about, because the step can be
/// moved, changed or removed later.
struct Note {
    std::string id; // Also the name of its files, without the ending
    Kind kind = Kind::Wrong;
    std::string text;               // Can be empty when the picture says it all
    std::vector<std::string> about; // Names of tools, fasteners and parts that the operator chose
    std::string name;               // Of the operator, as typed. Can be empty
    std::string instruction;        // The title
    std::string step;               // The ID
    std::string stepTitle;          // As it was then, like the number
    int stepNumber = 0;             // Counted from 1, among all steps of the instruction
    std::string place;              // Where the operator works, such as "Station 1, Left side". Can be empty
    bool hasPicture = false;        // The screen with the marks of the operator
    checklists::Moment written;

    friend bool operator==(const Note&, const Note&) = default;
};

enum class State {
    Open,
    Done,     // The instruction is changed
    Declined, // It stays as it is
};

/// The name of a state in files, in the browser viewer and in QML, such as "done"
[[nodiscard]] std::string_view NameOfState(State state);

/// How long operators still see a note after it was answered
inline constexpr std::chrono::days kShownAfterAnswer{7};

/// What the author did with a note. Never changed afterwards. The last answer counts.
struct Answer {
    std::string id;
    std::string note; // Its ID
    State state = State::Done;
    std::string text; // Can be empty
    std::string name; // Of the author, as typed. Can be empty
    checklists::Moment written;

    friend bool operator==(const Answer&, const Answer&) = default;
};

/// A note with its answers, the oldest first
struct Message {
    Note note;
    std::vector<Answer> answers;

    [[nodiscard]] State StateNow() const { return answers.empty() ? State::Open : answers.back().state; }
    /// Whether operators still need to see it
    [[nodiscard]] bool IsForOperators(const checklists::Moment& now) const {
        return StateNow() == State::Open || now.utc - answers.back().written.utc <= kShownAfterAnswer;
    }

    friend bool operator==(const Message&, const Message&) = default;
};

struct Found {
    std::vector<Message> messages;     // The latest first
    std::vector<std::string> problems; // Sentences for the user
};

[[nodiscard]] std::string ToJson(const Note& note);
[[nodiscard]] std::string ToJson(const Answer& answer);
[[nodiscard]] core::Result<Note> NoteFromJson(std::string_view json);
[[nodiscard]] core::Result<Answer> AnswerFromJson(std::string_view json);

/// The folder for feedback in a shop folder, or in the folder that a device keeps for itself. The functions below take it.
[[nodiscard]] std::filesystem::path FeedbackIn(const std::filesystem::path& folder);

/// Where the picture of a note is. Empty for a note without one.
[[nodiscard]] std::filesystem::path PictureOf(const Note& note, const std::filesystem::path& feedback);

/// Writes a note that has its ID. `picture` has the bytes of a JPEG file, or is empty.
[[nodiscard]] core::Result<bool> SaveNote(Note note, std::string_view picture, const std::filesystem::path& feedback);
[[nodiscard]] core::Result<bool> SaveAnswer(const Answer& answer, const std::filesystem::path& feedback);

/// All notes with their answers. A folder that is not there has none.
[[nodiscard]] Found ReadFeedback(const std::filesystem::path& feedback);

/// Moves the notes that a device kept to the shop. Deletes each only after it has read the copy back. Gives how many
/// arrived. After a failure, the rest is still on the device.
[[nodiscard]] core::Result<int> DeliverNotes(const std::filesystem::path& device, const std::filesystem::path& shop);

} // namespace instructor::feedback
