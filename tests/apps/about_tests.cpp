#include "about.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QTemporaryDir>

#include <algorithm>

namespace {

using instructor::shared::OpenSourceSoftware;
using instructor::shared::SoftwareIn;

void Write(const QString& path, const QByteArray& text) {
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(text);
}

TEST(About, ReadsTheTablesOfUsedSoftwareOnly) {
    const auto all = SoftwareIn(QStringLiteral("# List\n\n| Software | Version | License | Used for | From phase |\n| --- | --- | --- | --- | --- |\n"
                                               "| Model `small.en` | 1.2 | MIT | Speech | 3 |\n\nText | with a bar\n\n| Software | Why |\n| --- | --- |\n| Left out | GPL |\n"));
    ASSERT_EQ(all.size(), 1U);
    EXPECT_EQ(all[0].name, "Model small.en");
    EXPECT_EQ(all[0].version, "1.2");
    EXPECT_EQ(all[0].license, "MIT");
    EXPECT_EQ(all[0].use, "Speech");
}

TEST(About, NamesEveryLibraryOfVcpkg) {
    QFile manifest(QStringLiteral(INSTRUCTOR_MANIFEST));
    ASSERT_TRUE(manifest.open(QIODevice::ReadOnly));
    const auto libraries = QJsonDocument::fromJson(manifest.readAll()).object()[QStringLiteral("dependencies")].toArray();
    ASSERT_GT(libraries.size(), 10);
    // Those whose name in the list is another one
    const QMap<QString, QString> names{{"qtbase", "Qt Base"}, {"qtdeclarative", "Declarative"}, {"qtsvg", "SVG"}, {"qtwebengine", "Qt PDF"},
                                       {"gtest", "GoogleTest"}, {"nayuki-qr-code-generator", "QR Code generator by Nayuki"}};
    const auto plain = [](const QString& name) { return name.toLower().remove(QRegularExpression(QStringLiteral("[^a-z0-9]"))); };
    const auto all = OpenSourceSoftware();
    for (const auto& each : libraries) {
        const QString library = each.isString() ? each.toString() : each.toObject()[QStringLiteral("name")].toString();
        const QString wanted = plain(names.value(library, library));
        EXPECT_TRUE(std::any_of(all.begin(), all.end(), [&](const auto& software) { return plain(software.name).contains(wanted); }))
            << library.toStdString() << " is missing in docs/THIRD_PARTY.md";
    }
}

TEST(About, EverySoftwareHasALicense) {
    for (const auto& each : OpenSourceSoftware()) {
        EXPECT_FALSE(each.name.isEmpty() || each.version.isEmpty() || each.license.isEmpty() || each.use.isEmpty()) << each.name.toStdString();
        EXPECT_NE(each.name, "QtKeychain") << "It is only planned";
    }
}

TEST(About, FindsTheLicenseTexts) {
    const QTemporaryDir folder;
    Write(folder.filePath(QStringLiteral("zlib.txt")), "Zlib license");
    Write(folder.filePath(QStringLiteral("Assimp.txt")), "BSD \xC2\xA9");
    Write(folder.filePath(QStringLiteral("THIRD_PARTY.md")), "The list");
    EXPECT_EQ(instructor::shared::LicensesIn(folder.path()), (QStringList{"Assimp", "zlib"}));
    EXPECT_EQ(instructor::shared::LicenseText(folder.path(), "Assimp"), QStringLiteral("BSD \u00A9"));
    EXPECT_TRUE(instructor::shared::LicenseText(folder.path(), "unknown").isEmpty());
    EXPECT_TRUE(instructor::shared::LicensesIn(folder.filePath(QStringLiteral("none"))).isEmpty());
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
