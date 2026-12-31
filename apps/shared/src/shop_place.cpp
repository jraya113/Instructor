#include "shop_place.hpp"

#include "preview_mode.hpp"

#include <QDateTime>
#include <QSettings>
#include <QStandardPaths>

namespace instructor::shared {

namespace {
constexpr auto kShopSetting = "shopFolder";
} // namespace

std::filesystem::path PathOf(const QString& text) { return text.toStdU16String(); }

std::filesystem::path ShopFolder() { return IsPreview() ? std::filesystem::path() : PathOf(QSettings().value(kShopSetting).toString()); }

void SetShopFolder(const QString& folder) {
    if (!IsPreview()) {
        QSettings().setValue(kShopSetting, folder);
    }
}

std::filesystem::path DeviceFolder() {
    return PathOf(IsPreview() ? PreviewFolder() : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
}

checklists::Moment Now() {
    const auto now = QDateTime::currentDateTime();
    return {std::chrono::sys_seconds{std::chrono::seconds{now.toSecsSinceEpoch()}}, std::chrono::minutes{now.offsetFromUtc() / 60}};
}

} // namespace instructor::shared
