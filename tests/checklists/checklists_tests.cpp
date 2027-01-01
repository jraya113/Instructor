#include "instructor/checklists/calendar.hpp"
#include "instructor/checklists/gages.hpp"
#include "instructor/checklists/run.hpp"
#include "instructor/checklists/standard.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <fstream>
#include <map>
#include <set>

namespace {

using namespace instructor::checklists;
using instructor::core::AnswerKind;
using instructor::core::Checklist;
using instructor::core::ChecklistFromJson;
using instructor::core::Question;
using instructor::core::When;
using namespace std::chrono_literals;
using std::chrono::sys_days;

constexpr Day kToday = 2026y / 12 / 31;

GageList Gages() {
    GageList list;
    list.state = ListState::Read;
    list.gages = {{"CAL-14", "Caliper", 2027y / 4 / 30, true},
                  {"PG-21", "Plug gage", 2026y / 12 / 30, true},
                  {"TW-03", "Torque wrench", kToday, true},
                  {"MIC-1", "Micrometer", 2027y / 4 / 30, false}};
    return list;
}

Question Ask(AnswerKind kind, bool stop = true) {
    Question question;
    question.text = "Something";
    question.kind = kind;
    question.stop = stop;
    return question;
}

Question Length() {
    auto question = Ask(AnswerKind::Measure);
    question.min = 19.8;
    question.max = 20.2;
    question.unit = "mm";
    question.gage = "CAL-14";
    return question;
}

Run RunOf(const Question& question, Day today = kToday, GageList gages = Gages()) {
    Checklist checklist;
    checklist.Add(question);
    return {checklist, std::move(gages), today};
}

Judgement First(const Run& run) { return run.Judge(run.Checklist().questions.front()); }

TEST(Calendar, KnowsRealDaysOnly) {
    EXPECT_EQ(DayFrom("2027-04-30"), Day(2027y / 4 / 30));
    EXPECT_EQ(DayFrom("4/30/2027"), Day(2027y / 4 / 30));
    EXPECT_EQ(DayFrom("2028-02-29"), Day(2028y / 2 / 29));
    for (const auto* wrong : {"", "2027-02-29", "30/4/2027", "4/30/27", "2027-4-30", "2027-04-30 ", "30.04.2027", "soon"}) {
        EXPECT_EQ(DayFrom(wrong), std::nullopt) << wrong;
    }
}

TEST(Calendar, UsesTheLocalDateAroundMidnight) {
    const Moment evening{sys_days{2027y / 1 / 1} + 2h + 21min + 5s, -5h}; // New Year has begun in UTC, but not in New York
    EXPECT_EQ(evening.Today(), kToday);
    EXPECT_EQ(ToText(evening), "2026-12-31T21:21:05-05:00");
    EXPECT_EQ(MomentFrom(ToText(evening)), evening);
    const Moment india{sys_days{kToday} + 20h, 5h + 30min};
    EXPECT_EQ(ToText(india), "2027-01-01T01:30:00+05:30");
    EXPECT_EQ(MomentFrom(ToText(india)), india);
    for (const auto* wrong : {"", "2026-12-31", "2026-12-31T24:00:00+00:00", "2026-12-31T01:00:00", "2026-12-31T01:00:00+00:00x"}) {
        EXPECT_EQ(MomentFrom(wrong), std::nullopt) << wrong;
    }
}

TEST(Gages, MayBeUsedOnTheDayThatTheyAreDue) {
    const auto list = Gages();
    EXPECT_EQ(list.StateOf("cal-14", kToday), GageState::Ready);
    EXPECT_EQ(list.StateOf("TW-03", kToday), GageState::DueSoon);
    EXPECT_EQ(list.StateOf("TW-03", 2027y / 1 / 1), GageState::Overdue);
    EXPECT_EQ(list.StateOf("CAL-14", 2027y / 4 / 23), GageState::DueSoon);
    EXPECT_EQ(list.StateOf("CAL-14", 2027y / 4 / 22), GageState::Ready);
    EXPECT_EQ(list.StateOf("MIC-1", kToday), GageState::OutOfUse);
    EXPECT_EQ(list.StateOf("XX", kToday), GageState::Unknown);
}

TEST(Gages, AreReadFromSpreadsheets) {
    const auto own = GagesFromCsv(ToCsv(Gages()));
    ASSERT_TRUE(own) << own.error;
    EXPECT_EQ(own.value.gages, Gages().gages);

    const auto excel = GagesFromCsv("\xEF\xBB\xBFName;ID;Due;Status\r\n\"Caliper; 6 \"\"\";CAL-14;4/30/2027;\r\n;;;\r\n");
    ASSERT_TRUE(excel) << excel.error;
    EXPECT_EQ(excel.value.gages, (std::vector<Gage>{{"CAL-14", "Caliper; 6 \"", 2027y / 4 / 30, true}}));
}

TEST(Gages, NameTheRowThatIsWrong) {
    const auto errorOf = [](const std::string& rows) { return GagesFromCsv("id,name,due,status\n" + rows).error; };
    EXPECT_NE(errorOf("A,x,2027-13-01,").find("Gage A "), std::string::npos);
    EXPECT_NE(errorOf("A,x,2027-01-01,\n,x,2027-01-01,").find("number 2"), std::string::npos);
    EXPECT_NE(errorOf("A,x,2027-01-01,\na,x,2027-01-01,").find("twice"), std::string::npos);
    EXPECT_NE(errorOf("A,x,2027-01-01,lost").find("lost"), std::string::npos);
    EXPECT_FALSE(GagesFromCsv(""));
    EXPECT_FALSE(GagesFromCsv("A,x,2027-01-01"));
}

TEST(Checklists, StayTheSameInFiles) {
    Checklist checklist = CopyOf(StandardChecklists().front(), "ours", "Our start of shift");
    EXPECT_EQ(checklist.standard, "standard-shift-start");
    checklist.stations = {"station"};
    checklist.Add(Length());
    const auto back = ChecklistFromJson(ToJson(checklist));
    ASSERT_TRUE(back) << back.error;
    EXPECT_EQ(back.value, checklist);
    for (const auto* wrong : {"", "{}", "[]", R"({"id":"a","title":"b","when":"later","questions":[],"nextQuestion":1})"}) {
        EXPECT_FALSE(ChecklistFromJson(wrong)) << wrong;
    }
}

TEST(Checklists, NeverUseAnIdAgain) {
    Checklist checklist;
    checklist.Add({});
    checklist.questions.clear();
    EXPECT_EQ(checklist.Add({}).id, "q2");
}

TEST(Checklists, StandardOnesAreCompleteAndNobodyIsKeptFromGoingHome) {
    std::set<When> moments;
    for (const auto& checklist : StandardChecklists()) {
        moments.insert(checklist.when);
        std::set<std::string> ids;
        for (const auto& question : checklist.questions) {
            ids.insert(question.id);
            EXPECT_FALSE(question.text.empty());
            EXPECT_FALSE(checklist.when == When::ShiftEnd && question.stop) << question.text;
        }
        EXPECT_EQ(ids.size(), checklist.questions.size());
    }
    EXPECT_EQ(moments.size(), 4U);
}

TEST(Checklists, AskForEachToolAndGage) {
    const Situation situation{{{"Torque wrench", "10 Nm", 1}, {"Clamp", "", 2}}, {"CAL-14", "TW-03"}, {"Station 1"}};
    const auto prepared = Prepare(StandardChecklists().front(), situation);
    ASSERT_GE(prepared.questions.size(), 4U);
    EXPECT_EQ(prepared.questions[0].text, "Torque wrench, 10 Nm");
    EXPECT_EQ(prepared.questions[0].kind, AnswerKind::Ok);
    EXPECT_EQ(prepared.questions[1].text, "Clamp (2)");
    EXPECT_EQ(prepared.questions[2].gage, "CAL-14");
    EXPECT_EQ(prepared.questions[3].gage, "TW-03");
    EXPECT_NE(prepared.questions[2].id, prepared.questions[3].id);
}

TEST(Checklists, AskAboutTheOtherStationsAtTheEndOfAUnitOnly) {
    const Situation situation{{}, {}, {"Frame", "Left side"}};
    for (const auto& checklist : StandardChecklists()) {
        const auto questions = Prepare(checklist, situation).questions;
        const bool asks = questions.front().text == "The other stations have finished this unit: Frame, Left side";
        EXPECT_EQ(asks, checklist.when == When::UnitEnd) << checklist.title;
        EXPECT_TRUE(!asks || questions.front().stop);
    }
}

TEST(Answers, HaveToBeInsideTheLimits) {
    auto run = RunOf(Length());
    EXPECT_EQ(First(run).verdict, Verdict::Open);
    for (const auto* good : {"19.8", "20.2", "20", " 20,1 ", "+20.0"}) {
        run.SetValue("q1", good);
        EXPECT_EQ(First(run).verdict, Verdict::Good) << good;
    }
    for (const auto* bad : {"19.79", "20.21", "-20", "0"}) {
        run.SetValue("q1", bad);
        EXPECT_EQ(First(run).verdict, Verdict::Bad) << bad;
    }
    EXPECT_EQ(First(run).why, "Outside the limits: 19.8 to 20.2 mm.");
    for (const auto* unclear : {"", " ", "20 mm", "1,234.5", "20,125", "nan", "inf", "2e1", "+-20"}) {
        run.SetValue("q1", unclear);
        EXPECT_EQ(First(run).verdict, Verdict::Open) << unclear;
    }
    auto small = RunOf(Ask(AnswerKind::Measure));
    small.SetValue("q1", "-0,125");
    EXPECT_EQ(First(small).verdict, Verdict::Good);
    auto oneLimit = Length();
    oneLimit.max.reset();
    auto least = RunOf(oneLimit);
    least.SetValue("q1", "1000");
    EXPECT_EQ(First(least).verdict, Verdict::Good);
    least.SetValue("q1", "1");
    EXPECT_EQ(First(least).why, "Outside the limits: at least 19.8 mm.");
}

// tests/browser/answers.test.mjs tests the page for browsers with the same examples. It has no gage list.
TEST(Answers, AreJudgedAsInTheBrowser) {
    std::ifstream file(INSTRUCTOR_ANSWERS);
    const auto examples = nlohmann::json::parse(file);
    ASSERT_FALSE(examples.empty());
    const std::map<std::string, Verdict> verdicts{{"open", Verdict::Open}, {"good", Verdict::Good}, {"bad", Verdict::Bad}};
    for (const auto& example : examples) {
        auto question = example["question"];
        question["id"] = "q1";
        const nlohmann::json whole{{"id", "c"}, {"title", ""}, {"when", "step"}, {"questions", {question}}, {"nextQuestion", 2}};
        const auto checklist = ChecklistFromJson(whole.dump());
        ASSERT_TRUE(checklist) << example;
        instructor::checklists::Run run(checklist.value, {}, kToday); // Tests have a Run of their own.
        run.SetValue("q1", example["value"].get<std::string>());
        run.SetNote("q1", example["note"].get<std::string>());
        EXPECT_EQ(First(run), (Judgement{verdicts.at(example["verdict"].get<std::string>()), example["why"].get<std::string>()})) << example;
        EXPECT_EQ(run.Unfinished().empty(), example["isFinished"].get<bool>()) << example;
        if (example.contains("limits")) {
            EXPECT_EQ(LimitsOf(checklist.value.questions.front()), example["limits"].get<std::string>()) << example;
        }
    }
}

TEST(Answers, DoNotCountWithAGageThatIsOverdue) {
    auto question = Length();
    question.gage = "PG-21";
    auto run = RunOf(question);
    run.SetValue("q1", "20");
    EXPECT_EQ(First(run).verdict, Verdict::Bad);
    run.UseGage("q1", "CAL-14");
    EXPECT_EQ(First(run).verdict, Verdict::Open) << "It has to be measured again.";
    run.SetValue("q1", "20");
    EXPECT_EQ(First(run).verdict, Verdict::Good);

    auto gage = Ask(AnswerKind::Gage);
    for (const auto* id : {"PG-21", "MIC-1", "XX", ""}) {
        gage.gage = id;
        auto here = RunOf(gage);
        here.SetValue("q1", std::string(kOk));
        EXPECT_EQ(First(here).verdict, Verdict::Bad) << id;
    }
    gage.gage = "TW-03";
    auto soon = RunOf(gage);
    soon.SetValue("q1", std::string(kOk));
    EXPECT_EQ(First(soon), (Judgement{Verdict::Good, "The calibration of TW-03 is due on 2026-12-31."}));
}

TEST(Answers, SayWhenNobodyCouldLookAtTheGageList) {
    auto none = RunOf(Length(), kToday, {});
    none.SetValue("q1", "20");
    EXPECT_EQ(First(none).verdict, Verdict::Good);
    EXPECT_NE(First(none).why.find("label of CAL-14"), std::string::npos);
    GageList missing;
    missing.state = ListState::Missing;
    auto unknown = RunOf(Length(), kToday, missing);
    unknown.SetValue("q1", "20");
    EXPECT_EQ(First(unknown).verdict, Verdict::Bad);
}

TEST(Answers, DoNotTrustAClockThatIsBehind) {
    auto gages = Gages();
    gages.changed = kToday;
    auto run = RunOf(Length(), 2020y / 1 / 1, gages);
    run.SetValue("q1", "20");
    EXPECT_EQ(First(run).verdict, Verdict::Bad);
    EXPECT_NE(First(run).why.find("clock"), std::string::npos);
}

TEST(Answers, StopTheWorkOrNeedANote) {
    auto stops = RunOf(Ask(AnswerKind::Ok));
    EXPECT_FALSE(stops.Release("q1", "Lee", "Fine")) << "Nothing is wrong yet.";
    stops.SetValue("q1", std::string(kNotOk));
    stops.SetNote("q1", "Broken");
    EXPECT_EQ(stops.Unfinished().size(), 1U);
    EXPECT_FALSE(stops.Release("q1", " ", "Fine"));
    EXPECT_FALSE(stops.Release("q1", "Lee", ""));
    EXPECT_TRUE(stops.Release("q1", "Lee", "Spare is on its way"));
    EXPECT_TRUE(stops.Unfinished().empty());
    stops.SetValue("q1", std::string(kNotOk));
    EXPECT_EQ(stops.Unfinished().size(), 1U) << "A new answer needs a new release.";

    auto goesOn = RunOf(Ask(AnswerKind::Ok, false));
    goesOn.SetValue("q1", std::string(kNotOk));
    EXPECT_EQ(goesOn.Unfinished().size(), 1U);
    goesOn.SetNote("q1", "Oil is empty");
    EXPECT_TRUE(goesOn.Unfinished().empty());
}

TEST(Answers, OnlyNeedANoteForAnOverdueGageThatDoesNotStopTheWork) {
    auto question = Length();
    question.gage = "PG-21";
    question.stop = false;
    auto run = RunOf(question);
    run.SetNote("q1", "The new one comes tomorrow");
    EXPECT_EQ(run.Unfinished().size(), 1U) << "Nobody has measured yet";
    run.SetValue("q1", "20");
    EXPECT_EQ(First(run).verdict, Verdict::Bad) << "The record shows it";
    EXPECT_TRUE(run.Unfinished().empty());
}

} // namespace
