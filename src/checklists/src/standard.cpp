#include "instructor/checklists/standard.hpp"

#include <utility>

namespace instructor::checklists {

namespace {

using core::AnswerKind;
using core::Checklist;
using core::Question;
using core::When;

enum class IfBad { Stop, Note };

/// Puts together one checklist.
class Maker {
public:
    Maker(std::string id, std::string title, When when) {
        checklist_.id = std::move(id);
        checklist_.title = std::move(title);
        checklist_.when = when;
    }
    Maker& Heading(std::string heading) {
        heading_ = std::move(heading);
        return *this;
    }
    Maker& Ask(std::string text, IfBad ifBad, AnswerKind kind = AnswerKind::Ok) {
        Question question;
        question.heading = heading_;
        question.text = std::move(text);
        question.kind = kind;
        question.stop = ifBad == IfBad::Stop;
        checklist_.Add(std::move(question));
        return *this;
    }
    [[nodiscard]] Checklist Done() const { return checklist_; }

private:
    Checklist checklist_;
    std::string heading_;
};

Checklist StartOfShift() {
    return Maker("standard-shift-start", "Start of shift", When::ShiftStart)
        .Heading("Tools")
        .Ask("Each tool is here and not damaged", IfBad::Stop, AnswerKind::Tools)
        .Heading("Gages and calibration")
        .Ask("The gage is here and not damaged", IfBad::Stop, AnswerKind::Gage)
        .Heading("Station")
        .Ask("Protective equipment is on", IfBad::Stop)
        .Ask("Guards and emergency stop work", IfBad::Stop)
        .Ask("The right revision of the instruction is open", IfBad::Stop)
        .Ask("The bench is clean and clear", IfBad::Note)
        .Ask("Screws and other supplies are filled up", IfBad::Note)
        .Done();
}

Checklist BeforeTheJob() {
    return Maker("standard-unit-start", "Before the job", When::UnitStart)
        .Ask("Serial number or batch", IfBad::Stop, AnswerKind::Text)
        .Ask("All parts are here", IfBad::Stop)
        .Ask("No part is damaged", IfBad::Stop)
        .Done();
}

Checklist FinalInspection() {
    return Maker("standard-unit-end", "Final inspection", When::UnitEnd)
        .Ask("Serial number", IfBad::Stop, AnswerKind::Text)
        .Ask("All steps are done", IfBad::Stop)
        .Ask("All screws are tightened to their torque", IfBad::Stop)
        .Ask("Moving parts move freely", IfBad::Stop)
        .Ask("No scratches, chips or burrs", IfBad::Stop)
        .Ask("The label is on and can be read", IfBad::Stop)
        .Done();
}

/// Nothing here stops anyone, because people have to be able to go home.
Checklist EndOfShift() {
    return Maker("standard-shift-end", "End of shift", When::ShiftEnd)
        .Heading("Put away")
        .Ask("Each tool is back in its place", IfBad::Note, AnswerKind::Tools)
        .Ask("Torque wrenches are set to their lowest value", IfBad::Note)
        .Ask("Gages are clean and in their cases", IfBad::Note)
        .Ask("Damaged tools are marked and reported", IfBad::Note)
        .Heading("Ready for the next shift")
        .Ask("Unfinished units are labeled with their next step", IfBad::Note)
        .Ask("Screws and other supplies are filled up", IfBad::Note)
        .Ask("Bench and floor are clean, and waste is out", IfBad::Note)
        .Ask("Air and power are off where they should be", IfBad::Note)
        .Done();
}

} // namespace

const std::vector<Checklist>& StandardChecklists() {
    static const std::vector<Checklist> all{StartOfShift(), BeforeTheJob(), FinalInspection(), EndOfShift()};
    return all;
}

Checklist CopyOf(const Checklist& checklist, std::string id, std::string title) {
    Checklist copy = checklist;
    if (checklist.id.starts_with("standard-")) {
        copy.standard = checklist.id;
    }
    copy.id = std::move(id);
    copy.title = std::move(title);
    return copy;
}

} // namespace instructor::checklists
