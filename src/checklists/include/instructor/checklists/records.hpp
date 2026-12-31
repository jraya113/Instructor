#pragma once

#include "instructor/checklists/calendar.hpp"
#include "instructor/checklists/run.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace instructor::checklists {

/// Who filled in a checklist, and for what. Only the name has to be there.
struct Circumstances {
    std::string name; // Of the operator, as typed. It is not proof of who it was
    std::string station{}; // The ID
    std::string instruction{}; // The title
    std::string unit{}; // Its serial number
    std::string handover{}; // The note for the next shift
    std::string corrects{}; // The ID of an earlier record that this one takes the place of

    friend bool operator==(const Circumstances&, const Circumstances&) = default;
};

struct RecordLine {
    core::Question question; // As it was then
    Answer answer;
    std::string gage; // The one that was used. Can be empty
    Judgement judgement;

    friend bool operator==(const RecordLine&, const RecordLine&) = default;
};

/// A finished checklist. Never changed afterwards.
struct Record {
    std::string id; // Also the name of its file, without the ending
    std::string checklist; // The ID
    std::string title;
    core::When when = core::When::UnitEnd;
    Moment finished;
    Circumstances circumstances;
    std::vector<RecordLine> lines;

    friend bool operator==(const Record&, const Record&) = default;
};

/// Fails while the name is missing or questions are not finished.
[[nodiscard]] core::Result<Record> Finish(const Run& run, Circumstances circumstances, const Moment& now);

[[nodiscard]] std::string ToJson(const Record& record);
[[nodiscard]] core::Result<Record> RecordFromJson(std::string_view json);

/// One row for each answer, for a spreadsheet
[[nodiscard]] std::string ToCsv(const std::vector<Record>& records);

/// Writes a record into a folder for its month in `records`. Fails when there is a record with this ID already.
[[nodiscard]] core::Result<std::filesystem::path> SaveRecord(const Record& record, const std::filesystem::path& records);

struct FoundRecords {
    std::vector<Record> records;       // The latest first
    std::vector<std::string> problems; // A sentence for each file that cannot be read
};
[[nodiscard]] FoundRecords ReadRecords(const std::filesystem::path& records);

/// Moves the records that a device kept without the network into the folder of the shop. Deletes each only after it has
/// read the copy back. Gives how many arrived. After a failure, the rest is still on the device.
[[nodiscard]] core::Result<int> DeliverRecords(const std::filesystem::path& device, const std::filesystem::path& shop);

} // namespace instructor::checklists
