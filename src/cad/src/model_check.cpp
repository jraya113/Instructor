#include "instructor/cad/model_check.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/core/model_link.hpp"
#include "instructor/spark/spark_model.hpp"
#include "kept_ids.hpp"
#include "spark3d/io/file_formats.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

namespace instructor::cad {

namespace {

/// True when no other file has shapes of this one. The parts of assemblies and the data of some meshes can be apart.
bool HasAllInside(const std::filesystem::path& file) {
    const auto* format = spark3d::io::FormatOf(file);
    return format && !format->isMesh;
}

ModelCheck Failed(ModelState state, std::string problem) {
    ModelCheck check;
    check.state = state;
    check.problem = std::move(problem);
    return check;
}

} // namespace

ModelCheck CheckModel(const core::Model& before) {
    const auto source = before.source.value_or(core::ModelSource());
    const auto name = source.file.filename().u8string();
    const std::string file(name.begin(), name.end());
    std::error_code failed;
    if (!std::filesystem::is_regular_file(source.file, failed)) {
        return Failed(ModelState::Missing, "The model file " + file + " is not where it was.");
    }
    ModelCheck check;
    check.sha256 = core::Sha256Of(source.file); // Before the reading, so that a change during it is found the next time
    if (!check.sha256.empty() && check.sha256 == source.sha256 && HasAllInside(source.file)) {
        return check;
    }
    auto now = OpenModel(source.file, source.document);
    if (!now) {
        return Failed(ModelState::Unreadable, now.error);
    }
    const auto wasMissing = [&before](const std::string& part) { return std::ranges::find(before.notShown, part) != before.notShown.end(); };
    if (!std::ranges::all_of(now.value.notShown, wasMissing)) {
        return Failed(ModelState::NotWhole, "The model file " + file + " cannot be compared, because these parts of it cannot be read: " +
                                                core::NotShownNames(now.value) + ". Check that their files are there, and compare again.");
    }
    if (!spark::IsSparkFile(source.file)) {
        KeepIds(before, now.value);
    }
    check.changes = core::CompareModels(before, now.value);
    if (check.changes.Any()) {
        check.state = ModelState::Changed;
        check.now = std::move(now.value);
        check.now.source = core::ModelSource{source.file, check.sha256, source.document};
    }
    return check;
}

} // namespace instructor::cad
