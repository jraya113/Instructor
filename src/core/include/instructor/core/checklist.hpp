#pragma once

#include "instructor/core/result.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The parts of a checklist. docs/checklists.md has the design. src/checklists judges answers and keeps records.
namespace instructor::core {

enum class AnswerKind {
    Ok,      // OK or not OK
    Measure, // A number between two limits
    Text,    // Any text, such as a serial number
    Gage,    // A gage is here, and its calibration is not overdue. Without an ID: all gages of the instruction
    Tools,   // Stands for one question of the kind Ok for each tool of the instruction
};

struct Question {
    std::string id;      // Never used again in the same checklist, because records refer to it
    std::string heading; // Groups the questions, such as "Put away". Can be empty
    std::string text;
    AnswerKind kind = AnswerKind::Ok;
    std::optional<double> min; // Of a measurement. One of the two can be missing
    std::optional<double> max;
    std::string unit; // "mm"
    std::string gage; // The ID in the shop's list: the one to measure with, or the one to look at
    bool stop = true; // Not OK stops the work. Otherwise the operator has to write a note

    friend bool operator==(const Question&, const Question&) = default;
};

/// The moment that a checklist is for
enum class When {
    UnitStart,
    UnitEnd,
    ShiftStart,
    ShiftEnd,
    Step, // The measurements of one step, which Operator puts together for its record
};

struct Checklist {
    std::string id;
    std::string title;
    When when = When::UnitEnd;
    std::string standard;              // The ID of the standard checklist that this is a copy of. Can be empty
    std::vector<std::string> stations; // The IDs of the stations that it is for. Empty means all
    std::vector<Question> questions;
    int nextQuestion = 1; // The number in the ID of the next new question

    /// Adds a question at the end, and gives it its ID.
    Question& Add(Question question);

    friend bool operator==(const Checklist&, const Checklist&) = default;
};

/// As in project files and in the shop folder, as a JSON object
[[nodiscard]] std::string ToJson(const Checklist& checklist);

/// The error is a sentence for the user.
[[nodiscard]] Result<Checklist> ChecklistFromJson(std::string_view json);

} // namespace instructor::core
