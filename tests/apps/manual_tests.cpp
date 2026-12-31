// The user manual that is built into both apps

#include "manual.hpp"
#include "manual_text.hpp"

#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocument>

#include <gtest/gtest.h>

namespace {

using instructor::shared::FillManualText;
using instructor::shared::Manual;

constexpr auto kExample = "# Manual {#start}\nHello\n\n## Steps {#steps}\nAdd a step.\n\n### Not a topic\nMore\n\n## Tools {#tools}\nEach step has tools.\n";

TEST(ManualTest, ReadsHeadingsWithTheirText) {
    const Manual manual(QString::fromUtf8(kExample));
    ASSERT_EQ(manual.Topics().size(), 3U);
    EXPECT_EQ(manual.Topics()[1].id, QStringLiteral("steps"));
    EXPECT_EQ(manual.Topics()[1].title, QStringLiteral("Steps"));
    EXPECT_EQ(manual.Topics()[1].level, 2);
    EXPECT_TRUE(manual.Topics()[1].text.contains(QStringLiteral("Not a topic")));
    EXPECT_FALSE(manual.Find(QStringLiteral("nothing")));
}

TEST(ManualTest, ReadsFilesWithTheLineEndsOfWindows) {
    const Manual manual(QString::fromUtf8(kExample).replace(QLatin1Char('\n'), QStringLiteral("\r\n")));
    EXPECT_EQ(manual.Topics().size(), 3U);
}

TEST(ManualTest, FindsWordsInTitlesFirst) {
    const Manual manual(QString::fromUtf8(kExample));
    EXPECT_EQ(manual.Search(QStringLiteral("tools")), (std::vector<std::size_t>{2}));
    EXPECT_EQ(manual.Search(QStringLiteral(" STEP ")), (std::vector<std::size_t>{1, 2}));
    EXPECT_EQ(manual.Search(QStringLiteral("each tools")), (std::vector<std::size_t>{2}));
    EXPECT_TRUE(manual.Search(QStringLiteral("  ")).empty());
}

TEST(BuiltInManualTest, HasAPlaceForEveryone) {
    for (const auto* id : {"start", "author", "operator", "browser", "shortcuts", "problems"}) {
        EXPECT_TRUE(Manual::BuiltIn().Find(QString::fromLatin1(id))) << id;
    }
}

TEST(BuiltInManualTest, HasEveryIdOnceAndNoHeadingWithoutOne) {
    static const QRegularExpression heading(QStringLiteral("^#+ .*$"), QRegularExpression::MultilineOption);
    QSet<QString> ids;
    for (const auto& topic : Manual::BuiltIn().Topics()) {
        EXPECT_FALSE(ids.contains(topic.id)) << qPrintable(topic.id);
        ids << topic.id;
        EXPECT_FALSE(heading.match(topic.text).hasMatch()) << "A heading without an ID in " << qPrintable(topic.id);
        EXPECT_FALSE(topic.text.trimmed().isEmpty()) << qPrintable(topic.id);
    }
}

TEST(BuiltInManualTest, HasNoLinkThatLeadsNowhere) {
    static const QRegularExpression link(QStringLiteral("(!?)\\[([^\\]]*)\\]\\(([^)]*)\\)"));
    for (const auto& topic : Manual::BuiltIn().Topics()) {
        for (const auto& found : link.globalMatch(topic.text)) {
            const QString target = found.captured(3);
            const auto where = topic.id.toStdString() + ": " + target.toStdString();
            if (!found.captured(1).isEmpty()) {
                EXPECT_FALSE(QImage(Manual::Folder() + target).isNull()) << where;
                EXPECT_FALSE(found.captured(2).isEmpty()) << "No description in " << where;
            } else if (target.startsWith(QLatin1Char('#'))) {
                EXPECT_TRUE(Manual::BuiltIn().Find(target.mid(1))) << where;
            } else {
                EXPECT_TRUE(target.startsWith(QStringLiteral("https://"))) << where;
            }
        }
    }
}

TEST(BuiltInManualTest, UsesEveryPicture) {
    QString text;
    for (const auto& topic : Manual::BuiltIn().Topics()) {
        text += topic.text;
    }
    const auto pictures = QDir(Manual::Folder() + QStringLiteral("images")).entryList(QDir::Files);
    EXPECT_FALSE(pictures.isEmpty());
    for (const auto& picture : pictures) {
        EXPECT_TRUE(text.contains(QStringLiteral("(images/%1)").arg(picture))) << picture.toStdString();
    }
}

TEST(BuiltInManualTest, PicturesFitTheWidth) {
    QTextDocument document;
    FillManualText(document, QStringLiteral("![Author](images/author.png)"), 300.0, Qt::gray);
    EXPECT_TRUE(document.toHtml().contains(QStringLiteral("width=\"300\"")));
}

} // namespace

int main(int argc, char* argv[]) {
    const QGuiApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
