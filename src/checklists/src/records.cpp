#include "instructor/checklists/records.hpp"

#include "csv.hpp"
#include "spark3d/package/package.hpp"
#include "spark3d/package/safe_file.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>

namespace instructor::checklists {

namespace {

using nlohmann::json;
namespace fs = std::filesystem;

constexpr const char* kFormat = "Instructor record";
constexpr int kVersion = 1;
constexpr std::string_view kEnding = ".json";

// These names are in saved files. Add new ones, but never change one.
constexpr std::array kVerdicts{std::pair{Verdict::Good, "ok"}, std::pair{Verdict::Bad, "not ok"}, std::pair{Verdict::Released, "released"}};

const char* NameOf(Verdict verdict) {
    for (const auto& [each, name] : kVerdicts) {
        if (each == verdict) {
            return name;
        }
    }
    throw std::logic_error("A record has an open question");
}

Verdict VerdictFrom(const std::string& text) {
    for (const auto& [verdict, name] : kVerdicts) {
        if (text == name) {
            return verdict;
        }
    }
    throw std::runtime_error("Unknown verdict: " + text);
}

/// The time, the station and a random number, so that two devices never choose the same name
std::string NewId(const Moment& now, const std::string& station) {
    std::string id = ToText(Moment{now.utc, {}}).substr(0, 19); // In UTC, so that the names are in order
    std::erase_if(id, [](char c) { return c == ':' || c == '-'; });
    id += "Z_";
    for (const char c : station.substr(0, 40)) {
        const bool isSafe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
        id += isSafe ? c : '-';
    }
    id += '_';
    std::random_device random;
    for (int i = 0; i < 8; ++i) {
        id += "0123456789abcdef"[random() & 0xfU];
    }
    return id;
}

/// Only names as NewId makes them. A file from elsewhere could otherwise lead out of the folder.
bool IsSafeId(std::string_view id) {
    return !id.empty() && std::ranges::all_of(id, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

/// The questions go through the format of checklists, so that there is only one.
core::Checklist ChecklistOf(const Record& record) {
    core::Checklist checklist;
    checklist.id = record.checklist;
    checklist.title = record.title;
    checklist.when = record.when;
    for (const auto& line : record.lines) {
        checklist.questions.push_back(line.question);
    }
    return checklist;
}

std::optional<std::string> ReadFile(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(file), {}};
    return file.good() || file.eof() ? std::optional(std::move(bytes)) : std::nullopt;
}

std::string NameOf(const fs::path& path) {
    const auto name = path.filename().u8string();
    return {name.begin(), name.end()};
}

/// The files of records, also in the folders of the months. `problem` says why the folder cannot be read.
std::vector<fs::path> FilesIn(const fs::path& folder, std::error_code& problem) {
    std::vector<fs::path> files;
    if (!fs::exists(folder, problem)) {
        return files; // Nobody has finished a checklist yet, unless there is a problem.
    }
    for (fs::recursive_directory_iterator it(folder, problem), end; !problem && it != end; it.increment(problem)) {
        std::error_code ignored;
        if (it->is_regular_file(ignored) && it->path().extension() == kEnding) {
            files.push_back(it->path());
        }
    }
    std::ranges::sort(files);
    return files;
}

} // namespace

core::Result<Record> Finish(const Run& run, Circumstances circumstances, const Moment& now) {
    using Out = core::Result<Record>;
    if (const auto open = run.Unfinished().size(); open > 0) {
        return Out::Failure(open == 1 ? "One question is still open." : std::to_string(open) + " questions are still open.");
    }
    if (circumstances.name.find_first_not_of(' ') == std::string::npos) {
        return Out::Failure("Enter your name first.");
    }
    Record record;
    record.id = NewId(now, circumstances.station);
    record.checklist = run.Checklist().id;
    record.title = run.Checklist().title;
    record.when = run.Checklist().when;
    record.finished = now;
    record.circumstances = std::move(circumstances);
    for (const auto& question : run.Checklist().questions) {
        const auto answer = run.Answers().find(question.id);
        record.lines.push_back({question, answer == run.Answers().end() ? Answer() : answer->second, run.GageOf(question), run.Judge(question)});
    }
    return Out::Success(std::move(record));
}

std::string ToJson(const Record& record) {
    json lines = json::array();
    for (const auto& line : record.lines) {
        lines.push_back({{"value", line.answer.value},
                         {"otherGage", line.answer.gage},
                         {"gage", line.gage},
                         {"note", line.answer.note},
                         {"releasedBy", line.answer.releasedBy},
                         {"reason", line.answer.reason},
                         {"verdict", NameOf(line.judgement.verdict)},
                         {"why", line.judgement.why}});
    }
    const auto& about = record.circumstances;
    const json j{{"format", kFormat},
                 {"version", kVersion},
                 {"id", record.id},
                 {"checklist", json::parse(core::ToJson(ChecklistOf(record)))},
                 {"answers", lines}, // In the order of the questions
                 {"finished", ToText(record.finished)},
                 {"name", about.name},
                 {"station", about.station},
                 {"instruction", about.instruction},
                 {"unit", about.unit},
                 {"handover", about.handover},
                 {"corrects", about.corrects}};
    return j.dump(1);
}

core::Result<Record> RecordFromJson(std::string_view text) {
    using Out = core::Result<Record>;
    try {
        const json j = spark3d::package::IsTooDeep(text) ? json() : json::parse(text);
        if (j.at("format") != kFormat) {
            return Out::Failure("This is not a record of Instructor.");
        }
        if (j.at("version").get<int>() > kVersion) {
            return Out::Failure("The record was saved by a newer version of Instructor.");
        }
        auto checklist = core::ChecklistFromJson(j.at("checklist").dump());
        const auto finished = MomentFrom(j.at("finished").get<std::string>());
        const auto& answers = j.at("answers");
        if (!checklist || !finished || answers.size() != checklist.value.questions.size()) {
            return Out::Failure("The record is damaged.");
        }
        Record record;
        record.id = j.at("id").get<std::string>();
        record.checklist = checklist.value.id;
        record.title = checklist.value.title;
        record.when = checklist.value.when;
        record.finished = *finished;
        const auto about = [&j](const char* name) { return j.at(name).get<std::string>(); };
        record.circumstances = {about("name"), about("station"), about("instruction"), about("unit"), about("handover"), about("corrects")};
        for (std::size_t i = 0; i < answers.size(); ++i) {
            const auto part = [&each = answers[i]](const char* name) { return each.at(name).get<std::string>(); };
            record.lines.push_back({std::move(checklist.value.questions[i]),
                                    {part("value"), part("otherGage"), part("note"), part("releasedBy"), part("reason")},
                                    part("gage"),
                                    {VerdictFrom(part("verdict")), part("why")}});
        }
        return Out::Success(std::move(record));
    } catch (const std::exception&) {
        return Out::Failure("The record is damaged.");
    }
}

std::string ToCsv(const std::vector<Record>& records) {
    // The first bytes tell Excel that this is UTF-8.
    std::string csv = "\xEF\xBB\xBF" + CsvRow({"Finished", "Checklist", "Instruction", "Unit", "Station", "Name", "Heading", "Question", "Answer", "Unit of measure",
                                               "Gage", "Result", "Note", "Released by", "Reason", "Record", "Corrects"});
    for (const auto& record : records) {
        const auto& about = record.circumstances;
        for (const auto& line : record.lines) {
            csv += CsvRow({ToText(record.finished), record.title, about.instruction, about.unit, about.station, about.name, line.question.heading,
                           line.question.text, line.answer.value, line.question.unit, line.gage, NameOf(line.judgement.verdict), line.answer.note,
                           line.answer.releasedBy, line.answer.reason, record.id, about.corrects});
        }
    }
    return csv;
}

core::Result<fs::path> SaveRecord(const Record& record, const fs::path& records) {
    using Out = core::Result<fs::path>;
    if (!IsSafeId(record.id)) {
        return Out::Failure("The record cannot be saved, because its ID is damaged.");
    }
    const auto folder = records / ToText(record.finished.Today()).substr(0, 7);
    const auto path = folder / (record.id + std::string(kEnding));
    std::error_code problem;
    fs::create_directories(folder, problem);
    if (problem) {
        return Out::Failure("The record cannot be saved. " + problem.message());
    }
    if (fs::exists(path, problem) || problem) {
        return Out::Failure("The record " + record.id + " is there already. Records are never changed.");
    }
    try {
        const auto failure = spark3d::package::WriteSafely(path, ToJson(record));
        return failure.empty() ? Out::Success(path) : Out::Failure("The record cannot be saved. " + failure);
    } catch (const std::exception& failure) { // Text that is not UTF-8
        return Out::Failure(std::string("The record cannot be saved. ") + failure.what());
    }
}

FoundRecords ReadRecords(const fs::path& records) {
    FoundRecords found;
    std::error_code problem;
    for (const auto& path : FilesIn(records, problem)) {
        const auto bytes = ReadFile(path);
        auto record = bytes ? RecordFromJson(*bytes) : core::Result<Record>::Failure("The file cannot be read.");
        if (record) {
            found.records.push_back(std::move(record.value));
        } else {
            found.problems.push_back(NameOf(path) + ": " + record.error);
        }
    }
    if (problem) {
        found.problems.push_back("The folder of the records cannot be read. " + problem.message());
    }
    std::ranges::stable_sort(found.records, std::ranges::greater(), [](const auto& record) { return record.finished.utc; });
    return found;
}

core::Result<int> DeliverRecords(const fs::path& device, const fs::path& shop) {
    using Out = core::Result<int>;
    int count = 0;
    std::error_code problem;
    for (const auto& path : FilesIn(device, problem)) {
        const auto bytes = ReadFile(path);
        const auto record = bytes ? RecordFromJson(*bytes) : core::Result<Record>::Failure("The file cannot be read.");
        if (!record || !IsSafeId(record.value.id)) {
            return Out::Failure("The record " + NameOf(path) + " on this device cannot be sent. " + record.error);
        }
        const auto target = shop / ToText(record.value.finished.Today()).substr(0, 7) / (record.value.id + std::string(kEnding));
        // It can be there already, when the device was turned off right after copying it.
        if (ReadFile(target) != bytes) {
            if (const auto saved = SaveRecord(record.value, shop); !saved) {
                return Out::Failure(saved.error);
            }
            if (ReadFile(target) != bytes) {
                return Out::Failure("The record " + record.value.id + " did not arrive whole in the shop folder.");
            }
        }
        fs::remove(path, problem);
        if (problem) {
            break;
        }
        ++count;
    }
    return problem ? Out::Failure("The records on this device cannot be sent. " + problem.message()) : Out::Success(count);
}

} // namespace instructor::checklists
