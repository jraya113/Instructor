#include "instructor/checklists/run.hpp"

#include "instructor/checklists/number.hpp"

#include <algorithm>
#include <utility>

namespace instructor::checklists {

namespace {

using core::AnswerKind;
using core::Question;

bool IsBlank(std::string_view text) { return text.find_first_not_of(" \t\r\n") == std::string_view::npos; }

std::string TextOf(const core::Tool& tool) {
    return tool.name + (tool.setting.empty() ? "" : ", " + tool.setting) + (tool.count > 1 ? " (" + std::to_string(tool.count) + ")" : "");
}

Judgement JudgeMeasure(const Question& question, const std::string& value) {
    const auto number = NumberFrom(value);
    if (!number) {
        return {Verdict::Open, IsBlank(value) ? "" : "Type a clear number, such as 20.1 or 1234."};
    }
    if ((question.min && *number < *question.min) || (question.max && *number > *question.max)) {
        return {Verdict::Bad, "Outside the limits: " + LimitsOf(question) + "."};
    }
    return {Verdict::Good, {}};
}

} // namespace

std::string LimitsOf(const Question& question) {
    const auto unit = question.unit.empty() ? "" : " " + question.unit;
    if (question.min && question.max) {
        return NumberText(*question.min) + " to " + NumberText(*question.max) + unit;
    }
    if (!question.min && !question.max) {
        return {};
    }
    return question.min ? "at least " + NumberText(*question.min) + unit : "at most " + NumberText(*question.max) + unit;
}

core::Checklist Prepare(const core::Checklist& checklist, const Situation& situation) {
    core::Checklist prepared = checklist;
    prepared.questions.clear();
    if (checklist.when == core::When::UnitEnd && !situation.otherStations.empty()) {
        std::string names;
        for (const auto& name : situation.otherStations) {
            names += (names.empty() ? "" : ", ") + name;
        }
        Question others;
        others.id = "stations";
        others.text = "The other stations have finished this unit: " + names;
        prepared.questions.push_back(std::move(others));
    }
    for (const auto& question : checklist.questions) {
        // The added numbers keep the IDs apart. They only have to stay the same within one record.
        const auto add = [&](std::size_t i, AnswerKind kind, std::string text, std::string gage) {
            auto each = question;
            each.id += "." + std::to_string(i + 1);
            each.kind = kind;
            each.text = std::move(text);
            each.gage = std::move(gage);
            prepared.questions.push_back(std::move(each));
        };
        if (question.kind == AnswerKind::Tools) {
            for (std::size_t i = 0; i < situation.tools.size(); ++i) {
                add(i, AnswerKind::Ok, TextOf(situation.tools[i]), {});
            }
        } else if (question.kind == AnswerKind::Gage && question.gage.empty()) {
            for (std::size_t i = 0; i < situation.gages.size(); ++i) {
                add(i, AnswerKind::Gage, question.text, situation.gages[i]);
            }
        } else {
            prepared.questions.push_back(question);
        }
    }
    return prepared;
}

Run::Run(core::Checklist prepared, GageList gages, Day today) : checklist_(std::move(prepared)), gages_(std::move(gages)), today_(today) {}

void Run::SetValue(const std::string& question, std::string value) {
    auto& answer = answers_[question];
    answer.value = std::move(value);
    answer.releasedBy.clear();
    answer.reason.clear();
}

void Run::UseGage(const std::string& question, std::string gage) {
    SetValue(question, {});
    answers_[question].gage = std::move(gage);
}

void Run::SetNote(const std::string& question, std::string note) { answers_[question].note = std::move(note); }

bool Run::Release(const std::string& question, std::string lead, std::string reason) {
    const auto found = std::ranges::find(checklist_.questions, question, &Question::id);
    if (found == checklist_.questions.end() || IsBlank(lead) || IsBlank(reason) || Judge(*found).verdict != Verdict::Bad) {
        return false;
    }
    auto& answer = answers_[question];
    answer.releasedBy = std::move(lead);
    answer.reason = std::move(reason);
    return true;
}

std::string Run::GageOf(const Question& question) const {
    const auto answer = answers_.find(question.id);
    return answer != answers_.end() && !answer->second.gage.empty() ? answer->second.gage : question.gage;
}

Judgement Run::JudgeGage(const std::string& gage) const {
    if (gages_.state == ListState::None && !gage.empty()) {
        return {Verdict::Open, "There is no gage list here, so look at the calibration label of " + gage + "."};
    }
    if (gages_.state == ListState::Missing) {
        return {Verdict::Bad, "The gage list cannot be read, so nobody knows whether " + gage + " is due for calibration."};
    }
    if (!gages_.CanJudge(today_)) {
        return {Verdict::Bad, "The clock of this device is wrong, so it cannot tell whether " + gage + " is due for calibration. Set the clock first."};
    }
    const auto* known = gages_.Find(gage);
    switch (gages_.StateOf(gage, today_)) {
    case GageState::Unknown: return {Verdict::Bad, gage + " is not in the gage list."};
    case GageState::OutOfUse: return {Verdict::Bad, gage + " is out of use."};
    case GageState::Overdue: return {Verdict::Bad, "The calibration of " + gage + " was due on " + ToText(known->due) + ". Do not use it."};
    case GageState::DueSoon: return {Verdict::Open, "The calibration of " + gage + " is due on " + ToText(known->due) + "."};
    case GageState::Ready: break;
    }
    return {};
}

Judgement Run::Judge(const Question& question) const {
    const auto found = answers_.find(question.id);
    const Answer answer = found == answers_.end() ? Answer() : found->second;
    if (!answer.releasedBy.empty()) {
        return {Verdict::Released, "Released by " + answer.releasedBy + ": " + answer.reason};
    }
    const auto gage = GageOf(question);
    Judgement aboutGage;
    if (!gage.empty() || question.kind == AnswerKind::Gage) {
        aboutGage = JudgeGage(gage);
        if (aboutGage.verdict == Verdict::Bad) {
            return aboutGage; // Whatever the operator says about it or measures with it
        }
    }
    if (question.kind == AnswerKind::Measure) {
        auto judgement = JudgeMeasure(question, answer.value);
        return judgement.why.empty() ? Judgement{judgement.verdict, aboutGage.why} : judgement;
    }
    if (question.kind == AnswerKind::Text) {
        return {IsBlank(answer.value) ? Verdict::Open : Verdict::Good, {}};
    }
    return {answer.value == kOk ? Verdict::Good : answer.value == kNotOk ? Verdict::Bad : Verdict::Open, aboutGage.why};
}

std::vector<std::string> Run::Unfinished() const {
    std::vector<std::string> unfinished;
    for (const auto& question : checklist_.questions) {
        const auto verdict = Judge(question).verdict;
        const auto answer = answers_.find(question.id);
        // With an overdue gage it is Bad before anyone has answered. A note alone does not take the place of the answer.
        const bool isAnswered = answer != answers_.end() && (question.kind == AnswerKind::Measure ? NumberFrom(answer->second.value).has_value() : !IsBlank(answer->second.value));
        const bool hasNote = answer != answers_.end() && !IsBlank(answer->second.note);
        if (verdict == Verdict::Open || (verdict == Verdict::Bad && (question.stop || !hasNote || !isAnswered))) {
            unfinished.push_back(question.id);
        }
    }
    return unfinished;
}

} // namespace instructor::checklists
