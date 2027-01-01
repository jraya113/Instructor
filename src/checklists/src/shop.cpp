#include "instructor/checklists/shop.hpp"

#include "instructor/checklists/files.hpp"
#include "instructor/checklists/standard.hpp"
#include "spark3d/package/safe_file.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <iterator>
#include <set>
#include <system_error>
#include <utility>

namespace instructor::checklists {

namespace {

namespace fs = std::filesystem;

constexpr const char* kChecklists = "checklists";
constexpr const char* kGages = "gages.csv";

/// The day in UTC. A day more or less does not matter for noticing a clock that is wrong.
Day DayOfChange(const fs::path& file) {
    std::error_code problem;
    const auto changed = fs::last_write_time(file, problem);
    if (problem) {
        return {};
    }
    // Not every compiler has std::chrono::clock_cast yet.
    const auto age = std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - changed);
    return Day{std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now() - age - std::chrono::days{1})};
}

GageList GagesIn(const fs::path& folder, std::vector<std::string>& problems) {
    GageList list;
    std::error_code problem;
    if (!fs::exists(folder / kGages, problem) && !problem) {
        return list;
    }
    const auto csv = ReadFile(folder / kGages);
    auto read = csv ? GagesFromCsv(*csv) : core::Result<GageList>::Failure("The gage list cannot be read.");
    if (!read) {
        problems.push_back(read.error);
        list.state = ListState::Missing;
        return list;
    }
    list = std::move(read.value);
    list.changed = DayOfChange(folder / kGages);
    return list;
}

Shop Read(const fs::path& folder) {
    Shop shop;
    shop.gages = GagesIn(folder, shop.problems);
    std::error_code problem;
    std::vector<fs::path> files;
    if (fs::exists(folder / kChecklists, problem)) {
        for (fs::directory_iterator it(folder / kChecklists, problem), end; !problem && it != end; it.increment(problem)) {
            if (it->path().extension() == ".json") {
                files.push_back(it->path());
            }
        }
    }
    if (problem) {
        shop.problems.push_back("The checklists of the shop cannot be read. " + problem.message());
    }
    std::ranges::sort(files);
    for (const auto& file : files) {
        const auto json = ReadFile(file);
        auto checklist = json ? core::ChecklistFromJson(*json) : core::Result<core::Checklist>::Failure("The checklist cannot be read.");
        if (checklist) {
            shop.checklists.push_back(std::move(checklist.value));
        } else {
            shop.problems.push_back(NameOf(file) + ": " + checklist.error);
        }
    }
    return shop;
}

/// Puts the new copy beside the old one first, so that a half copy never takes its place.
void KeepCopy(const fs::path& shop, const fs::path& device) {
    const auto next = fs::path(device).concat(".new");
    const auto quiet = std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing;
    std::error_code problem;
    fs::remove_all(next, problem);
    fs::create_directories(next, problem);
    if (!problem && fs::exists(shop / kChecklists, problem)) {
        fs::copy(shop / kChecklists, next / kChecklists, quiet, problem);
    }
    if (!problem && fs::exists(shop / kGages, problem)) {
        fs::copy_file(shop / kGages, next / kGages, problem);
        if (!problem) {
            fs::last_write_time(next / kGages, fs::last_write_time(shop / kGages, problem), problem); // For DayOfChange
        }
    }
    if (!problem) {
        fs::remove_all(device, problem);
        fs::rename(next, device, problem);
    }
}

core::Result<bool> Save(const fs::path& file, const std::string& bytes) {
    using Out = core::Result<bool>;
    std::error_code problem;
    fs::create_directories(file.parent_path(), problem);
    const auto failure = problem ? problem.message() : spark3d::package::WriteSafely(file, bytes);
    return failure.empty() ? Out::Success(true) : Out::Failure(NameOf(file) + " cannot be saved in the shop folder. " + failure);
}

const core::Checklist* FindIn(const Shop& shop, const std::string& id) {
    const auto found = std::ranges::find(shop.checklists, id, &core::Checklist::id);
    return found == shop.checklists.end() ? nullptr : &*found;
}

bool AreSame(const core::Checklist* a, const core::Checklist* b) { return a && b ? *a == *b : a == b; }

/// The IDs of the checklists that are new, changed or gone.
std::set<std::string> Changed(const Shop& before, const Shop& after) {
    std::set<std::string> changed;
    for (const auto* shop : {&before, &after}) {
        for (const auto& checklist : shop->checklists) {
            if (!AreSame(FindIn(before, checklist.id), FindIn(after, checklist.id))) {
                changed.insert(checklist.id);
            }
        }
    }
    return changed;
}

core::Result<bool> Remove(const fs::path& file) {
    std::error_code problem;
    fs::remove(file, problem);
    return problem ? core::Result<bool>::Failure(NameOf(file) + " cannot be removed from the shop folder. " + problem.message()) : core::Result<bool>::Success(true);
}

} // namespace

Shop ReadShop(const fs::path& shop, const fs::path& device) {
    std::error_code problem;
    if (fs::is_directory(shop, problem)) {
        auto read = Read(shop);
        if (read.problems.empty()) { // A copy that worked is better than a new one that does not.
            KeepCopy(shop, device);
        }
        return read;
    }
    const bool hasCopy = fs::is_directory(device, problem);
    Shop copy = hasCopy ? Read(device) : Shop();
    copy.isCopy = true;
    if (!hasCopy) {
        copy.gages.state = ListState::Missing;
    }
    copy.problems.insert(copy.problems.begin(), hasCopy ? "The shop folder cannot be reached. The checklists and the gage list are the last ones that this device has read."
                                                        : "The shop folder cannot be reached, and this device has never read it.");
    return copy;
}

std::vector<core::Checklist> ChecklistsFor(const Shop& shop, core::When when, std::string_view station) {
    const auto pick = [&](const std::vector<core::Checklist>& from) {
        std::vector<core::Checklist> found;
        std::ranges::copy_if(from, std::back_inserter(found), [&](const auto& checklist) {
            return checklist.when == when && (checklist.stations.empty() || std::ranges::find(checklist.stations, station) != checklist.stations.end());
        });
        return found;
    };
    const auto own = pick(shop.checklists);
    return own.empty() ? pick(StandardChecklists()) : own;
}

core::Result<bool> SaveChecklist(const core::Checklist& checklist, const fs::path& shop) {
    const bool isSafe = !checklist.id.empty() && std::ranges::all_of(checklist.id, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
    });
    if (!isSafe) {
        return core::Result<bool>::Failure("The checklist cannot be saved, because its ID is damaged.");
    }
    try {
        return Save(shop / kChecklists / (checklist.id + ".json"), ToJson(checklist));
    } catch (const std::exception& problem) { // Text that is not UTF-8
        return core::Result<bool>::Failure(std::string("The checklist cannot be saved. ") + problem.what());
    }
}

core::Result<bool> SaveGages(const GageList& gages, const fs::path& shop) { return Save(shop / kGages, ToCsv(gages)); }

core::Result<bool> SaveChanges(const Shop& before, const Shop& after, const fs::path& shop) {
    using Out = core::Result<bool>;
    std::error_code problem;
    if (before.isCopy || !fs::is_directory(shop, problem)) {
        return Out::Failure("The shop folder cannot be reached, so nothing can be saved.");
    }
    const auto now = Read(shop);
    const auto changed = Changed(before, after);
    const bool hasNewGages = before.gages.gages != after.gages.gages;
    const bool isTaken = std::ranges::any_of(changed, [&](const auto& id) { return !AreSame(FindIn(before, id), FindIn(now, id)); });
    if (isTaken || (hasNewGages && (now.gages.state != before.gages.state || now.gages.gages != before.gages.gages))) {
        return Out::Failure("Someone else has changed the same list meanwhile, so nothing was saved. Open this window again to see it.");
    }
    if (hasNewGages && now.gages.hasOtherColumns) {
        return Out::Failure("The gage list has more columns than Spark Assembler knows, and they would be lost. Change gages.csv in a spreadsheet instead.");
    }
    for (const auto& id : changed) {
        const auto* checklist = FindIn(after, id);
        if (const auto done = checklist ? SaveChecklist(*checklist, shop) : Remove(shop / kChecklists / (id + ".json")); !done) {
            return done;
        }
    }
    if (hasNewGages) {
        return after.gages.gages.empty() ? Remove(shop / kGages) : SaveGages(after.gages, shop);
    }
    return Out::Success(true);
}

fs::path RecordsIn(const fs::path& folder) { return folder / "records"; }

} // namespace instructor::checklists
