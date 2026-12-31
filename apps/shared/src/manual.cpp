#include "manual.hpp"

#include <QFile>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace instructor::shared {

namespace {

bool HasAll(const QString& text, const QStringList& words) {
    return std::ranges::all_of(words, [&text](const QString& word) { return text.contains(word, Qt::CaseInsensitive); });
}

QString ReadBuiltIn() {
    QFile file(Manual::Folder() + QStringLiteral("manual.md"));
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

} // namespace

Manual::Manual(const QString& markdown) {
    static const QRegularExpression heading(QStringLiteral("^(#{1,4}) (.+?) \\{#([\\w-]+)\\}$"));
    const QStringList lines = QString(markdown).remove(QLatin1Char('\r')).split(QLatin1Char('\n'));
    for (const auto& line : lines) {
        if (const auto match = heading.match(line); match.hasMatch()) {
            topics_.push_back({match.captured(3), match.captured(2), static_cast<int>(match.capturedLength(1)), {}});
        } else if (!topics_.empty()) {
            topics_.back().text += line + QLatin1Char('\n');
        }
    }
}

const Manual& Manual::BuiltIn() {
    static const Manual manual(ReadBuiltIn());
    return manual;
}

QString Manual::Folder() {
    return QStringLiteral(":/manual/");
}

std::optional<std::size_t> Manual::Find(const QString& id) const {
    const auto found = std::ranges::find(topics_, id, &ManualTopic::id);
    return found == topics_.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - topics_.begin()));
}

std::vector<std::size_t> Manual::Search(const QString& words) const {
    const QStringList wanted = words.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    std::vector<std::size_t> inTitle;
    std::vector<std::size_t> inText;
    if (wanted.isEmpty()) {
        return inTitle;
    }
    for (std::size_t i = 0; i < topics_.size(); ++i) {
        if (HasAll(topics_[i].title, wanted)) {
            inTitle.push_back(i);
        } else if (HasAll(topics_[i].title + QLatin1Char('\n') + topics_[i].text, wanted)) {
            inText.push_back(i);
        }
    }
    inTitle.insert(inTitle.end(), inText.begin(), inText.end());
    return inTitle;
}

} // namespace instructor::shared
