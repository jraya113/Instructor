#include "records_page.hpp"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace instructor::desktop {

using checklists::Verdict;

namespace {

constexpr qsizetype kMostProblems = 5;

QString Text(const std::string& text) {
    return QString::fromStdString(text);
}

QTreeWidget* MakeTable(const QStringList& columns, const char* name, QWidget* parent) {
    auto* table = new QTreeWidget(parent);
    table->setObjectName(QString::fromLatin1(name));
    table->setRootIsDecorated(false);
    table->setHeaderLabels(columns);
    table->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    return table;
}

QString TimeOf(const checklists::Record& record) {
    return Text(ToText(record.finished)).left(16).replace(QLatin1Char('T'), QLatin1Char(' ')); // Local time, to the minute
}

QString ResultOf(const checklists::Record& record) {
    const auto count = [&record](Verdict verdict) {
        return static_cast<int>(std::ranges::count_if(record.lines, [verdict](const auto& line) { return line.judgement.verdict == verdict; }));
    };
    QStringList parts;
    if (const int bad = count(Verdict::Bad); bad > 0) {
        parts << RecordsPage::tr("%1 not OK").arg(bad);
    }
    if (const int released = count(Verdict::Released); released > 0) {
        parts << RecordsPage::tr("%1 released").arg(released);
    }
    return parts.isEmpty() ? RecordsPage::tr("OK") : parts.join(QStringLiteral(", "));
}

QString RemarkOf(const checklists::RecordLine& line) {
    QStringList parts{Text(line.judgement.why), Text(line.answer.note)};
    if (!line.answer.releasedBy.empty() && line.judgement.why.find(line.answer.releasedBy) == std::string::npos) {
        parts << RecordsPage::tr("Released by %1: %2").arg(Text(line.answer.releasedBy), Text(line.answer.reason));
    }
    parts.removeAll(QString());
    return parts.join(QLatin1Char(' '));
}

} // namespace

RecordsPage::RecordsPage(std::vector<core::Station> stations, QWidget* parent) : QWidget(parent), stations_(std::move(stations)) {
    auto* rows = new QVBoxLayout(this);
    auto* top = new QHBoxLayout();
    search_ = new QLineEdit(this);
    search_->setObjectName(QStringLiteral("recordSearch"));
    search_->setClearButtonEnabled(true);
    search_->setPlaceholderText(tr("Search a date, unit, gage, station or name"));
    export_ = new QPushButton(tr("Export for a spreadsheet..."), this);
    export_->setAutoDefault(false);
    top->addWidget(search_, 1);
    top->addWidget(export_);
    rows->addLayout(top);
    list_ = MakeTable({tr("Finished"), tr("Checklist"), tr("Unit"), tr("Instruction"), tr("Station"), tr("Name"), tr("Result")}, "records", this);
    lines_ = MakeTable({tr("Question"), tr("Answer"), tr("Gage"), tr("Remark")}, "recordLines", this);
    rows->addWidget(list_, 3);
    rows->addWidget(lines_, 2);
    problems_ = new QLabel(this);
    problems_->setTextFormat(Qt::PlainText);
    problems_->setWordWrap(true);
    rows->addWidget(problems_);
    connect(search_, &QLineEdit::textChanged, this, &RecordsPage::ShowList);
    connect(list_, &QTreeWidget::currentItemChanged, this, &RecordsPage::ShowLines);
    connect(export_, &QPushButton::clicked, this, &RecordsPage::AskWhereToExport);
    SetRecords({});
}

void RecordsPage::SetRecords(checklists::FoundRecords found) {
    records_ = std::move(found.records);
    QStringList problems;
    for (const auto& problem : found.problems) {
        problems << Text(problem);
    }
    if (const auto more = problems.size() - kMostProblems; more > 0) {
        problems = problems.first(kMostProblems) << tr("And %1 more files.").arg(more);
    }
    problems_->setText(problems.join(QLatin1Char('\n')));
    problems_->setVisible(!problems.isEmpty());
    ShowList();
}

QString RecordsPage::StationOf(const checklists::Record& record) const {
    const auto known = std::ranges::find(stations_, record.circumstances.station, &core::Station::id);
    return Text(known == stations_.end() ? record.circumstances.station : known->name);
}

bool RecordsPage::Matches(const checklists::Record& record, const QString& word) const {
    const auto has = [&word](const QString& text) { return text.contains(word, Qt::CaseInsensitive); };
    const auto& about = record.circumstances;
    return has(TimeOf(record)) || has(Text(record.title)) || has(Text(about.unit)) || has(Text(about.instruction)) || has(StationOf(record)) || has(Text(about.name)) ||
           std::ranges::any_of(record.lines, [&](const auto& line) { return has(Text(line.gage)); });
}

void RecordsPage::ShowList() {
    const auto words = search_->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    list_->clear();
    shown_.clear();
    for (std::size_t i = 0; i < records_.size(); ++i) {
        const auto& record = records_[i];
        if (!std::ranges::all_of(words, [&](const auto& word) { return Matches(record, word); })) {
            continue;
        }
        const auto& about = record.circumstances;
        shown_.push_back(i);
        new QTreeWidgetItem(list_, {TimeOf(record), Text(record.title), Text(about.unit), Text(about.instruction), StationOf(record), Text(about.name), ResultOf(record)});
    }
    export_->setEnabled(!shown_.empty());
    list_->setCurrentItem(list_->topLevelItem(0));
    ShowLines();
}

void RecordsPage::ShowLines() {
    lines_->clear();
    const int row = list_->indexOfTopLevelItem(list_->currentItem());
    if (row < 0) {
        return;
    }
    const auto& record = records_[shown_[static_cast<std::size_t>(row)]];
    for (const auto& line : record.lines) {
        const auto unit = line.question.unit.empty() ? QString() : QLatin1Char(' ') + Text(line.question.unit);
        new QTreeWidgetItem(lines_, {Text(line.question.text), Text(line.answer.value) + unit, Text(line.gage), RemarkOf(line)});
    }
    if (!record.circumstances.handover.empty()) {
        new QTreeWidgetItem(lines_, {tr("Note for the next shift"), Text(record.circumstances.handover)});
    }
}

std::vector<checklists::Record> RecordsPage::Shown() const {
    std::vector<checklists::Record> shown;
    for (const auto i : shown_) {
        shown.push_back(records_[i]);
    }
    return shown;
}

QString RecordsPage::ExportTo(const QString& path) const {
    QSaveFile file(path);
    const auto csv = checklists::ToCsv(Shown());
    if (!file.open(QIODevice::WriteOnly) || file.write(csv.data(), static_cast<qint64>(csv.size())) < 0 || !file.commit()) {
        return tr("The records cannot be saved there. %1").arg(file.errorString());
    }
    return {};
}

void RecordsPage::AskWhereToExport() {
    const QString path = QFileDialog::getSaveFileName(this, tr("Export records"), tr("records.csv"), tr("Tables for spreadsheets (*.csv)"));
    if (path.isEmpty()) {
        return;
    }
    if (const QString problem = ExportTo(path); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Not saved"), problem.toHtmlEscaped());
    }
}

} // namespace instructor::desktop
