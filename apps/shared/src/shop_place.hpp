#pragma once

#include "instructor/checklists/calendar.hpp"

#include <QString>

#include <filesystem>

// Where the files of the shop are, and what time it is there
namespace instructor::shared {

[[nodiscard]] std::filesystem::path PathOf(const QString& text);

/// The folder that the devices of a shop share, as someone chose it on this device. Empty without one.
[[nodiscard]] std::filesystem::path ShopFolder();
void SetShopFolder(const QString& folder);

/// Where this app keeps what is only on this device, such as notes and records that wait for the network
[[nodiscard]] std::filesystem::path DeviceFolder();

[[nodiscard]] checklists::Moment Now();

} // namespace instructor::shared
