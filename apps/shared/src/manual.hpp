#pragma once

#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

namespace instructor::shared {

/// One heading of the manual with the text below it, up to the next heading.
struct ManualTopic {
    QString id; // For links, such as "steps"
    QString title;
    int level = 1; // 1 is the title of the manual, 2 a chapter, and so on.
    QString text;  // Markdown, without the heading
};

/// The user manual, which is built into both apps. Its only source is apps/shared/manual/manual.md.
class Manual {
public:
    /// Reads Markdown whose headings look like "## Write steps {#steps}". Those without an ID are only text.
    explicit Manual(const QString& markdown);

    /// The one that is built in
    [[nodiscard]] static const Manual& BuiltIn();
    /// Where the pictures of the built-in one are, for links such as "images/author.png"
    [[nodiscard]] static QString Folder();

    [[nodiscard]] const std::vector<ManualTopic>& Topics() const { return topics_; }
    [[nodiscard]] std::optional<std::size_t> Find(const QString& id) const;
    /// All topics whose title or text has every word of `words`. Those with all of them in the title come first.
    [[nodiscard]] std::vector<std::size_t> Search(const QString& words) const;

private:
    std::vector<ManualTopic> topics_;
};

} // namespace instructor::shared
