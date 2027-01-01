#include "manual_window.hpp"

#include "manual_text.hpp"

#include <QAbstractTextDocumentLayout>
#include <QDesktopServices>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

namespace instructor::desktop {

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr double kWidestPicture = 720.0;

QTreeWidgetItem* MakeRow(const shared::ManualTopic& topic) {
    auto* row = new QTreeWidgetItem({topic.title});
    row->setData(0, kIdRole, topic.id);
    row->setToolTip(0, topic.title);
    return row;
}

} // namespace

ManualWindow::ManualWindow(const shared::Manual& manual, QWidget* parent) : QWidget(parent, Qt::Window), manual_(manual) {
    setWindowTitle(tr("Spark Assembler user manual"));
    resize(1120, 800);

    auto* side = new QWidget(this);
    auto* rows = new QVBoxLayout(side);
    rows->setContentsMargins(0, 0, 0, 0);
    search_ = new QLineEdit(side);
    search_->setObjectName(QStringLiteral("manualSearch"));
    search_->setPlaceholderText(tr("Search the manual"));
    search_->setAccessibleName(tr("Search the manual"));
    search_->setClearButtonEnabled(true);
    rows->addWidget(search_);
    contents_ = new QTreeWidget(side);
    contents_->setObjectName(QStringLiteral("manualContents"));
    contents_->setAccessibleName(tr("Contents"));
    contents_->setHeaderHidden(true);
    rows->addWidget(contents_, 1);

    text_ = new QTextBrowser(this);
    text_->setObjectName(QStringLiteral("manualText"));
    text_->setOpenLinks(false); // FollowLink opens them.
    text_->document()->setDocumentMargin(24);

    auto* split = new QSplitter(this);
    split->addWidget(side);
    split->addWidget(text_);
    split->setStretchFactor(1, 1);
    split->setSizes({310, 810});
    auto* all = new QVBoxLayout(this);
    all->addWidget(split);

    FillText();
    FillContents();
    connect(search_, &QLineEdit::textChanged, this, &ManualWindow::Search);
    connect(contents_, &QTreeWidget::currentItemChanged, this, [this](const QTreeWidgetItem* row) {
        if (row) {
            ShowTopic(row->data(0, kIdRole).toString());
        }
    });
    connect(text_, &QTextBrowser::anchorClicked, this, &ManualWindow::FollowLink);
}

void ManualWindow::FillText() {
    QString all;
    for (const auto& topic : manual_.Topics()) {
        all += QString(topic.level, QLatin1Char('#')) + QLatin1Char(' ') + topic.title + QLatin1Char('\n') + topic.text;
    }
    shared::FillManualText(*text_->document(), all, kWidestPicture, palette().mid().color());
    text_->moveCursor(QTextCursor::Start); // The window opens where the cursor is, and filling in the text leaves it at the end.
    MarkHeadings();
}

void ManualWindow::MarkHeadings() {
    std::size_t next = 0;
    for (auto block = text_->document()->begin(); block.isValid() && next < manual_.Topics().size(); block = block.next()) {
        if (block.blockFormat().headingLevel() == 0) {
            continue;
        }
        QTextCursor cursor(block);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat anchor;
        anchor.setAnchor(true);
        anchor.setAnchorNames({manual_.Topics()[next].id});
        cursor.mergeCharFormat(anchor);
        ++next;
    }
}

void ManualWindow::FillContents() {
    const QSignalBlocker quiet(contents_);
    contents_->clear();
    contents_->setRootIsDecorated(true);
    std::vector<QTreeWidgetItem*> above; // The last row of each level
    for (const auto& topic : manual_.Topics()) {
        auto* row = MakeRow(topic);
        // The title of the manual and the chapters are at the top.
        const auto depth = static_cast<std::size_t>(std::max(topic.level - 2, 0));
        above.resize(std::min(above.size(), depth));
        if (above.empty()) {
            contents_->addTopLevelItem(row);
        } else {
            above.back()->addChild(row);
        }
        above.push_back(row);
    }
}

void ManualWindow::Search(const QString& words) {
    if (words.trimmed().isEmpty()) {
        FillContents();
        ShowTopic(topic_);
        return;
    }
    const QSignalBlocker quiet(contents_);
    contents_->clear();
    contents_->setRootIsDecorated(false);
    for (const auto found : manual_.Search(words)) {
        contents_->addTopLevelItem(MakeRow(manual_.Topics()[found]));
    }
    if (contents_->topLevelItemCount() == 0) {
        auto* nothing = new QTreeWidgetItem({tr("Nothing was found. Try fewer words.")});
        nothing->setFlags(Qt::NoItemFlags);
        contents_->addTopLevelItem(nothing);
    }
}

void ManualWindow::ShowTopic(const QString& id) {
    if (!manual_.Find(id)) {
        return;
    }
    topic_ = id;
    // Qt lays out a long text bit by bit. Asking for the last block finishes that, so the place of the topic is its final one.
    static_cast<void>(text_->document()->documentLayout()->blockBoundingRect(text_->document()->lastBlock()));
    text_->scrollToAnchor(id);
    const QSignalBlocker quiet(contents_);
    for (QTreeWidgetItemIterator row(contents_); *row; ++row) {
        if ((*row)->data(0, kIdRole).toString() == id) {
            contents_->setCurrentItem(*row);
            contents_->scrollToItem(*row);
            return;
        }
    }
    contents_->setCurrentItem(nullptr); // It is not among those that were found.
}

void ManualWindow::FollowLink(const QUrl& link) {
    if (link.hasFragment() && link.path().isEmpty()) {
        ShowTopic(link.fragment());
    } else {
        QDesktopServices::openUrl(link);
    }
}

} // namespace instructor::desktop
