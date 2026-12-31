// What Operator tells after a unit: whether a record was made, and where it is

#include "checklist_runner.hpp"

#include "preview_mode.hpp"
#include "shop_place.hpp"

#include <QDir>

namespace instructor::tablet {

namespace {

QString Shown(const std::filesystem::path& folder) {
    return QDir::toNativeSeparators(QString::fromStdU16String(folder.u16string()));
}

} // namespace

QString ChecklistRunner::Result() const {
    if (!finishedUnit_ || finishedUnit_->isNew) {
        return {};
    }
    const auto& [unit, records, isNew] = *finishedUnit_;
    const QString done = unit.empty() ? tr("The unit is finished.") : tr("Unit %1 is finished.").arg(QString::fromStdString(unit));
    const auto with = [&done](const QString& what) { return done + QLatin1Char(' ') + what; };
    if (shared::IsPreview()) {
        return with(tr("This is a preview, so nothing is kept."));
    }
    if (records == 0) {
        return with(tr("Nothing was recorded, because no checklist or measurement was asked for."));
    }
    const QString saved = records == 1 ? tr("Its record is saved") : tr("Its %1 records are saved").arg(records);
    if (HasShop() && areRecordsInShop_) {
        return with(tr("%1 in the shop folder: %2").arg(saved, Shown(checklists::RecordsIn(shopFolder_))));
    }
    if (HasShop()) {
        return with(sending_.isRunning() ? tr("%1 on this device, and on the way to the shop folder.").arg(saved)
                                         : tr("%1 on this device, until the shop folder can be reached again.").arg(saved));
    }
    return with(tr("%1 on this device: %2").arg(saved, Shown(checklists::RecordsIn(shared::DeviceFolder()))));
}

void ChecklistRunner::forgetResult() {
    if (finishedUnit_ && !finishedUnit_->isNew) {
        finishedUnit_.reset();
        emit resultChanged();
    }
}

} // namespace instructor::tablet
