#pragma once

#include <QString>
#include <QStringList>

#include <vector>

// What both apps say about themselves
namespace instructor::shared {

/// "Trial 6 (0.1.0)"
[[nodiscard]] QString VersionText();

/// What the open source software is for the user, in a few sentences
[[nodiscard]] QString OpenSourceText();

struct Software {
    QString name;
    QString version;
    QString license;
    QString use;
};

/// The open source software of docs/THIRD_PARTY.md, which is inside of the apps, by name
[[nodiscard]] std::vector<Software> OpenSourceSoftware();

/// The rows of each table that begins with the columns Software, Version, License and Used for
[[nodiscard]] std::vector<Software> SoftwareIn(const QString& document);

/// Beside the program in a package. A program that was just built has none.
[[nodiscard]] QString LicenseFolder();

/// The names of the license texts in a folder, such as "zlib". They also stand for the small libraries that others need.
[[nodiscard]] QStringList LicensesIn(const QString& folder);

/// Empty when there is none with this name
[[nodiscard]] QString LicenseText(const QString& folder, const QString& name);

} // namespace instructor::shared
