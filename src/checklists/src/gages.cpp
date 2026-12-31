#include "instructor/checklists/gages.hpp"

#include "csv.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <optional>

namespace instructor::checklists {

namespace {

char Small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool IsSame(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, {}, Small, Small);
}

} // namespace

const Gage* GageList::Find(std::string_view id) const {
    const auto found = std::ranges::find_if(gages, [id](const auto& gage) { return IsSame(gage.id, id); });
    return found == gages.end() ? nullptr : &*found;
}

GageState GageList::StateOf(std::string_view id, Day today) const {
    const auto* gage = Find(id);
    if (!gage) {
        return GageState::Unknown;
    }
    if (!gage->inUse) {
        return GageState::OutOfUse;
    }
    const auto left = std::chrono::sys_days{gage->due} - std::chrono::sys_days{today};
    if (left < std::chrono::days{0}) {
        return GageState::Overdue;
    }
    return left <= std::chrono::days{warnDays} ? GageState::DueSoon : GageState::Ready;
}

core::Result<GageList> GagesFromCsv(std::string_view csv) {
    using Out = core::Result<GageList>;
    const auto rows = ReadCsv(csv);
    const auto column = [&rows](std::string_view name) -> std::optional<std::size_t> {
        const auto found = std::ranges::find_if(rows.front(), [name](const auto& cell) { return IsSame(cell, name); });
        return found == rows.front().end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - rows.front().begin()));
    };
    if (rows.empty() || !column("id") || !column("due")) {
        return Out::Failure("The gage list needs a first row with the names of its columns: id, name, due and status.");
    }
    const auto id = *column("id"), due = *column("due");
    const auto name = column("name"), status = column("status");

    GageList list;
    list.state = ListState::Read;
    list.hasOtherColumns = std::ranges::any_of(rows.front(), [](const auto& cell) {
        return !cell.empty() && std::ranges::none_of(std::array{"id", "name", "due", "status"}, [&cell](const char* known) { return IsSame(cell, known); });
    });
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const auto cell = [&row = rows[i]](std::optional<std::size_t> at) { return at && *at < row.size() ? row[*at] : std::string(); };
        const auto wrong = [&](const std::string& what) {
            return Out::Failure("Gage " + (cell(id).empty() ? "number " + std::to_string(i) : cell(id)) + " in the gage list " + what);
        };
        if (cell(id).empty()) {
            return wrong("has no ID.");
        }
        if (list.Find(cell(id))) {
            return wrong("is there twice.");
        }
        const auto day = DayFrom(cell(due));
        if (!day) {
            return wrong("has no clear date for its calibration. Write it as 2027-04-30.");
        }
        const auto state = cell(status);
        if (!state.empty() && !IsSame(state, "in use") && !IsSame(state, "out of use")) {
            return wrong("has the status \"" + state + "\". Write \"in use\" or \"out of use\".");
        }
        list.gages.push_back({cell(id), cell(name), *day, !IsSame(state, "out of use")});
    }
    return Out::Success(std::move(list));
}

std::string ToCsv(const GageList& list) {
    std::string csv = CsvRow({"id", "name", "due", "status"});
    for (const auto& gage : list.gages) {
        csv += CsvRow({gage.id, gage.name, ToText(gage.due), gage.inUse ? "in use" : "out of use"});
    }
    return csv;
}

} // namespace instructor::checklists
