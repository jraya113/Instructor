#include "csv.hpp"

#include "instructor/checklists/number.hpp"

#include <algorithm>
#include <utility>

namespace instructor::checklists {

namespace {

constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF"; // Excel puts it at the start.

std::string Trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t");
    return first == std::string_view::npos ? std::string() : std::string(text.substr(first, text.find_last_not_of(" \t") - first + 1));
}

bool IsFormula(const std::string& cell) {
    return !cell.empty() && std::string_view("=+-@\t\r").find(cell.front()) != std::string_view::npos && !NumberFrom(cell);
}

} // namespace

std::vector<std::vector<std::string>> ReadCsv(std::string_view text) {
    if (text.starts_with(kByteOrderMark)) {
        text.remove_prefix(kByteOrderMark.size());
    }
    const auto firstLine = text.substr(0, text.find_first_of("\r\n"));
    const char separator = std::ranges::count(firstLine, ';') > std::ranges::count(firstLine, ',') ? ';' : ',';

    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string cell;
    bool isQuoted = false;
    const auto endCell = [&] { row.push_back(Trimmed(std::exchange(cell, {}))); };
    const auto endRow = [&] {
        endCell();
        if (std::ranges::any_of(row, [](const auto& each) { return !each.empty(); })) {
            rows.push_back(row);
        }
        row.clear();
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (isQuoted) {
            if (c != '"') {
                cell += c;
            } else if (text.substr(i + 1).starts_with('"')) {
                cell += text[++i]; // Two of them stand for one.
            } else {
                isQuoted = false;
            }
        } else if (c == '"') {
            isQuoted = true;
        } else if (c == separator) {
            endCell();
        } else if (c == '\n' || c == '\r') {
            endRow();
        } else {
            cell += c;
        }
    }
    endRow();
    return rows;
}

std::string CsvRow(const std::vector<std::string>& cells) {
    std::string line;
    for (const auto& each : cells) {
        const std::string cell = IsFormula(each) ? "'" + each : each;
        line += line.empty() ? "" : ",";
        line += '"';
        for (const char c : cell) {
            line += c == '"' ? std::string("\"\"") : std::string(1, c);
        }
        line += '"';
    }
    return line + "\r\n";
}

} // namespace instructor::checklists
