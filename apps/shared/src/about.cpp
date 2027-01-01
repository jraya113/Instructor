#include "about.hpp"

#include "instructor/core/version.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>

#include <algorithm>

namespace instructor::shared {

namespace {

QString Tr(const char* text) { return QCoreApplication::translate("About", text); }

QString Read(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

/// "| a | b |" gives "a" and "b". Nothing for a line that is no row
QStringList CellsOf(const QString& line) {
    const QString row = line.trimmed();
    if (row.size() < 2 || !row.startsWith(QLatin1Char('|')) || !row.endsWith(QLatin1Char('|'))) {
        return {};
    }
    QStringList cells = row.sliced(1, row.size() - 2).split(QLatin1Char('|'));
    for (auto& cell : cells) {
        cell = cell.remove(QLatin1Char('`')).trimmed();
    }
    return cells;
}

} // namespace

QString VersionText() {
    const auto version = core::Version();
    return QStringLiteral("%1 (%2)").arg(QStringLiteral(INSTRUCTOR_RELEASE), QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size())));
}

QString OpenSourceText() {
    return Tr("Spark Assembler uses the open source software in this list. Qt, Open CASCADE, FFmpeg and LAME are used under the LGPL, as separate library files "
              "that you may replace. The exact versions and build settings are at https://github.com/jraya113/Instructor.");
}

std::vector<Software> SoftwareIn(const QString& document) {
    static const QStringList kColumns{QStringLiteral("Software"), QStringLiteral("Version"), QStringLiteral("License"), QStringLiteral("Used for")};
    std::vector<Software> all;
    bool inTable = false;
    for (const auto& line : document.split(QLatin1Char('\n'))) {
        const auto cells = CellsOf(line);
        if (cells.size() < kColumns.size()) {
            inTable = false;
        } else if (cells.first(kColumns.size()) == kColumns) {
            inTable = true;
        } else if (inTable && !cells[0].startsWith(QLatin1String("---"))) {
            all.push_back({cells[0], cells[1], cells[2], cells[3]});
        }
    }
    return all;
}

std::vector<Software> OpenSourceSoftware() {
    auto all = SoftwareIn(Read(QStringLiteral(":/about/THIRD_PARTY.md")));
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
    return all;
}

QString LicenseFolder() { return QCoreApplication::applicationDirPath() + QStringLiteral("/licenses"); }

QStringList LicensesIn(const QString& folder) {
    QStringList names = QDir(folder).entryList({QStringLiteral("*.txt")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (auto& name : names) {
        name.chop(4); // ".txt"
    }
    return names;
}

QString LicenseText(const QString& folder, const QString& name) {
    return LicensesIn(folder).contains(name) ? Read(QDir(folder).filePath(name + QStringLiteral(".txt"))) : QString();
}

} // namespace instructor::shared
