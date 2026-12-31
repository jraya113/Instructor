#pragma once

#include "instructor/checklists/gages.hpp"
#include "instructor/core/checklist.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// The folder on the network that the devices of a shop share. docs/checklists.md lists what is in it.
namespace instructor::checklists {

struct Shop {
    std::vector<core::Checklist> checklists;
    GageList gages;
    bool isCopy = false;               // The shop folder could not be reached, so this is what the device read last
    std::vector<std::string> problems; // Sentences for the user
};

/// Reads the shop folder, and keeps a copy of it in the folder `device`. Reads that copy when the shop folder cannot
/// be reached. Can take long on a slow network.
[[nodiscard]] Shop ReadShop(const std::filesystem::path& shop, const std::filesystem::path& device);

/// Those for a moment, at a station. Without a checklist of the shop's own for this moment, the standard one. A shop
/// that wants none has one without questions.
[[nodiscard]] std::vector<core::Checklist> ChecklistsFor(const Shop& shop, core::When when, std::string_view station);

/// Writes what is different between the two: `before` as ReadShop gave it, and `after` as someone changed it. Writes
/// nothing when someone else has changed the same things meanwhile. Without any gage, the shop keeps no list.
[[nodiscard]] core::Result<bool> SaveChanges(const Shop& before, const Shop& after, const std::filesystem::path& shop);

[[nodiscard]] core::Result<bool> SaveChecklist(const core::Checklist& checklist, const std::filesystem::path& shop);
[[nodiscard]] core::Result<bool> SaveGages(const GageList& gages, const std::filesystem::path& shop);

[[nodiscard]] std::filesystem::path RecordsIn(const std::filesystem::path& folder);

} // namespace instructor::checklists
