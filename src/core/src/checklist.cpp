#include "instructor/core/checklist.hpp"

#include "checklist_json.hpp"
#include "spark3d/package/package.hpp"

#include <array>
#include <stdexcept>
#include <utility>

namespace instructor::core {

namespace {

using nlohmann::json;

// These names are in saved files. Add new ones, but never change one.
constexpr std::array kKinds{std::pair{AnswerKind::Ok, "ok"}, std::pair{AnswerKind::Measure, "measure"}, std::pair{AnswerKind::Text, "text"},
                            std::pair{AnswerKind::Gage, "gage"}, std::pair{AnswerKind::Tools, "tools"}};
constexpr std::array kMoments{std::pair{When::UnitStart, "unit-start"}, std::pair{When::UnitEnd, "unit-end"},
                              std::pair{When::ShiftStart, "shift-start"}, std::pair{When::ShiftEnd, "shift-end"},
                              std::pair{When::Step, "step"}};

template <typename Names, typename Value>
const char* NameOf(const Names& names, Value value) {
    for (const auto& [each, name] : names) {
        if (each == value) {
            return name;
        }
    }
    throw std::logic_error("A value has no name");
}

template <typename Names>
auto ValueFrom(const Names& names, const std::string& text) {
    for (const auto& [value, name] : names) {
        if (text == name) {
            return value;
        }
    }
    throw std::runtime_error("Unknown name: " + text);
}

} // namespace

json QuestionToJson(const Question& question) {
    json j{{"id", question.id}, {"kind", NameOf(kKinds, question.kind)}, {"stop", question.stop}};
    const auto add = [&j](const char* name, const std::string& text) {
        if (!text.empty()) {
            j[name] = text;
        }
    };
    add("heading", question.heading);
    add("text", question.text);
    add("unit", question.unit);
    add("gage", question.gage);
    if (question.min) {
        j["min"] = *question.min;
    }
    if (question.max) {
        j["max"] = *question.max;
    }
    return j;
}

Question QuestionFrom(const json& j) {
    Question question;
    question.id = j.at("id").get<std::string>();
    question.heading = j.value("heading", std::string());
    question.text = j.value("text", std::string());
    question.kind = ValueFrom(kKinds, j.at("kind").get<std::string>());
    if (const auto min = j.find("min"); min != j.end()) {
        question.min = min->get<double>();
    }
    if (const auto max = j.find("max"); max != j.end()) {
        question.max = max->get<double>();
    }
    question.unit = j.value("unit", std::string());
    question.gage = j.value("gage", std::string());
    question.stop = j.at("stop").get<bool>();
    return question;
}

Question& Checklist::Add(Question question) {
    question.id = "q" + std::to_string(nextQuestion++);
    return questions.emplace_back(std::move(question));
}

json ChecklistToJson(const Checklist& checklist) {
    json questions = json::array();
    for (const auto& question : checklist.questions) {
        questions.push_back(QuestionToJson(question));
    }
    return {{"id", checklist.id},
            {"title", checklist.title},
            {"when", NameOf(kMoments, checklist.when)},
            {"standard", checklist.standard},
            {"stations", checklist.stations},
            {"questions", questions},
            {"nextQuestion", checklist.nextQuestion}};
}

Checklist ChecklistFrom(const json& j) {
    Checklist checklist;
    checklist.id = j.at("id").get<std::string>();
    checklist.title = j.at("title").get<std::string>();
    checklist.when = ValueFrom(kMoments, j.at("when").get<std::string>());
    checklist.standard = j.value("standard", std::string());
    checklist.stations = j.value("stations", std::vector<std::string>());
    for (const auto& question : j.at("questions")) {
        checklist.questions.push_back(QuestionFrom(question));
    }
    checklist.nextQuestion = j.at("nextQuestion").get<int>();
    return checklist;
}

std::string ToJson(const Checklist& checklist) { return ChecklistToJson(checklist).dump(1); }

Result<Checklist> ChecklistFromJson(std::string_view text) {
    using Out = Result<Checklist>;
    try {
        return Out::Success(ChecklistFrom(spark3d::package::IsTooDeep(text) ? json() : json::parse(text)));
    } catch (const std::exception&) {
        return Out::Failure("The checklist is damaged, or it was saved by a newer version of Spark Assembler.");
    }
}

} // namespace instructor::core
