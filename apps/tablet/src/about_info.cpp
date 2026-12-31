#include "about_info.hpp"

#include "about.hpp"

#include <QVariantMap>

namespace instructor::tablet {

QString AboutInfo::Version() { return shared::VersionText(); }

QString AboutInfo::Text() { return shared::OpenSourceText(); }

QString AboutInfo::DefaultFolder() { return shared::LicenseFolder(); }

QVariantList AboutInfo::Software() {
    QVariantList all;
    for (const auto& each : shared::OpenSourceSoftware()) {
        all.append(QVariantMap{{QStringLiteral("name"), each.name},
                               {QStringLiteral("details"), QStringLiteral("%1, %2").arg(each.version, each.license)},
                               {QStringLiteral("use"), each.use}});
    }
    return all;
}

QStringList AboutInfo::Licenses() const { return shared::LicensesIn(folder_); }

QStringList AboutInfo::linesOf(const QString& license) const { return shared::LicenseText(folder_, license).remove(QLatin1Char('\r')).split(QLatin1Char('\n')); }

} // namespace instructor::tablet
