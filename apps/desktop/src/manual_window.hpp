#pragma once

#include "manual.hpp"

#include <QWidget>

class QLineEdit;
class QTextBrowser;
class QTreeWidget;
class QUrl;

namespace instructor::desktop {

/// Shows the user manual in a window of its own, so that it can stay open beside Author.
/// The contents and the search are at the left, the text at the right.
class ManualWindow final : public QWidget {
    Q_OBJECT

public:
    explicit ManualWindow(const shared::Manual& manual, QWidget* parent = nullptr);

    /// Scrolls to a topic and marks it in the contents. An unknown one changes nothing.
    void ShowTopic(const QString& id);
    /// The one that was shown last
    [[nodiscard]] QString Topic() const { return topic_; }

private:
    void FillText();
    void MarkHeadings(); // So that links find them
    void FillContents();
    void Search(const QString& words);
    void FollowLink(const QUrl& link);

    const shared::Manual& manual_;
    QString topic_;
    QLineEdit* search_ = nullptr;
    QTreeWidget* contents_ = nullptr; // All topics, or those that were found
    QTextBrowser* text_ = nullptr;
};

} // namespace instructor::desktop
