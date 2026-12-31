#include "manual_pages.hpp"

#include "manual.hpp"
#include "manual_text.hpp"

#include <QFont>
#include <QRegularExpression>
#include <QTextDocument>
#include <QVariantMap>

#include <cstddef>

namespace instructor::tablet {

namespace {

constexpr int kDeepestPage = 3; // Headings below it are on the page of the one above.

bool BeginsPage(const shared::ManualTopic& topic) {
    return topic.level <= kDeepestPage;
}

} // namespace

QVariantList ManualPages::Pages() const {
    QVariantList pages;
    for (const auto& topic : shared::Manual::BuiltIn().Topics()) {
        if (BeginsPage(topic)) {
            pages << QVariantMap{{QStringLiteral("id"), topic.id}, {QStringLiteral("title"), topic.title}, {QStringLiteral("isChapter"), topic.level < kDeepestPage}};
        }
    }
    return pages;
}

int ManualPages::pageOf(const QString& topic) const {
    int page = -1;
    for (const auto& each : shared::Manual::BuiltIn().Topics()) {
        if (BeginsPage(each)) {
            ++page;
        }
        if (each.id == topic) {
            return page;
        }
    }
    return -1;
}

QString ManualPages::text(int page, double width, const QString& family, int pixelSize, const QColor& lines) const {
    QString markdown;
    int current = -1;
    for (const auto& topic : shared::Manual::BuiltIn().Topics()) {
        if (BeginsPage(topic)) {
            ++current;
        }
        if (current == page) {
            markdown += QString(topic.level, QLatin1Char('#')) + QLatin1Char(' ') + topic.title + QLatin1Char('\n') + topic.text;
        }
    }
    QTextDocument document;
    QFont font(family);
    font.setPixelSize(pixelSize);
    document.setDefaultFont(font);
    shared::FillManualText(document, markdown, width, lines);
    static const QRegularExpression linkColor(QStringLiteral("(?<=[ ;\"])color:#[0-9a-f]+;?"));
    // A heading in HTML brings a size of its own, which would win over the one that is set.
    static const QRegularExpression headingTag(QStringLiteral("<(/?)h[1-6]\\b"));
    return document.toHtml().remove(linkColor).replace(headingTag, QStringLiteral("<\\1p")); // The screen has its own color for links.
}

} // namespace instructor::tablet
