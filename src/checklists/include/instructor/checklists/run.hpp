#pragma once

#include "instructor/checklists/calendar.hpp"
#include "instructor/checklists/gages.hpp"
#include "instructor/core/checklist.hpp"
#include "instructor/core/project.hpp"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace instructor::checklists {

inline constexpr std::string_view kOk = "ok"; // Also for a gage that is here
inline constexpr std::string_view kNotOk = "not ok";

struct Answer {
    std::string value; // kOk or kNotOk, the number as it was typed, or the text. Empty is no answer yet
    std::string gage;  // The one that was used instead of the one in the question. Can be empty
    std::string note;  // What is wrong
    std::string releasedBy; // The lead who lets the work go on although this is not OK
    std::string reason;     // Of the lead

    friend bool operator==(const Answer&, const Answer&) = default;
};

enum class Verdict { Open, Good, Bad, Released };

struct Judgement {
    Verdict verdict = Verdict::Open;
    std::string why; // A sentence for the operator, such as when a calibration was due. Can be empty

    friend bool operator==(const Judgement&, const Judgement&) = default;
};

/// "19.8 to 20.2 mm", or with one limit "at least 19.8 mm". Empty without limits
[[nodiscard]] std::string LimitsOf(const core::Question& question);

/// What an instruction and the shop add to a checklist
struct Situation {
    std::vector<core::Tool> tools;  // Of the instruction, see core::NeededFor
    std::vector<std::string> gages; // The IDs of those that the instruction uses
    /// The names of the other stations that work on the unit. The device cannot know whether they are done, so the
    /// operator confirms it before a checklist of the kind When::UnitEnd.
    std::vector<std::string> otherStations;
};

/// The questions as the operator sees them: one for each tool and gage in place of those that stand for all.
[[nodiscard]] core::Checklist Prepare(const core::Checklist& checklist, const Situation& situation);

/// A checklist while someone fills it in
class Run {
public:
    Run(core::Checklist prepared, GageList gages, Day today);

    [[nodiscard]] const core::Checklist& Checklist() const { return checklist_; }
    [[nodiscard]] const std::map<std::string, Answer>& Answers() const { return answers_; } // By the ID of the question

    /// A new value takes back what a lead released before.
    void SetValue(const std::string& question, std::string value);
    /// Uses another gage. The operator then answers the question again.
    void UseGage(const std::string& question, std::string gage);
    void SetNote(const std::string& question, std::string note);
    /// Only for an answer that is not OK, and only with both a name and a reason. Tells if it did it.
    bool Release(const std::string& question, std::string lead, std::string reason);

    [[nodiscard]] Judgement Judge(const core::Question& question) const;
    /// The IDs of the questions that keep the checklist from being finished
    [[nodiscard]] std::vector<std::string> Unfinished() const;
    /// The gage that a question is about now. Empty when it needs none
    [[nodiscard]] std::string GageOf(const core::Question& question) const;

private:
    [[nodiscard]] Judgement JudgeGage(const std::string& gage) const; // Open for a gage that may be used

    core::Checklist checklist_;
    GageList gages_;
    Day today_;
    std::map<std::string, Answer> answers_;
};

} // namespace instructor::checklists
