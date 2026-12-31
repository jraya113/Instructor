#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace instructor::checklists {

/// The rows of a CSV file, with commas or, as Excel writes it in many countries, semicolons. Empty rows are left out.
[[nodiscard]] std::vector<std::vector<std::string>> ReadCsv(std::string_view text);

/// One row with its line end. A text that a spreadsheet would run as a formula gets a ' before it.
[[nodiscard]] std::string CsvRow(const std::vector<std::string>& cells);

} // namespace instructor::checklists
