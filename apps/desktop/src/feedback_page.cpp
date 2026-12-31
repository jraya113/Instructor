#include "feedback_page.hpp"

#include "instructor/core/instruction_name.hpp"
#include "instructor/checklists/files.hpp"
#include "shop_place.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <algorithm>
#include <utility>

namespace instructor::desktop {

using feedback::Kind;
using feedback::Message;
using feedback::State;

namespace {

constexpr int kEvery = 60 * 1000; // Milliseconds between two looks into the shop folder
constexpr auto kNameSetting = "feedbackName";
constexpr QSize kPreview{360, 220};

QString Text(const std::string& text) { return QString::fromStdString(text); }

QString NameOf(Kind kind) {
    switch (kind) {
    case Kind::Wrong: return FeedbackPage::tr("Something is wrong");
    case Kind::Order: return FeedbackPage::tr("Out of sequence");
    case Kind::Tool: return FeedbackPage::tr("Wrong tool");
    case Kind::Fastener: return FeedbackPage::tr("Wrong fastener");
    case Kind::Part: return FeedbackPage::tr("Wrong part");
    case Kind::Unclear: return FeedbackPage::tr("Not clear");
    case Kind::Idea: return FeedbackPage::tr("Idea");
    }
    return {};
}

QString NameOf(State state) {
    switch (state) {
    case State::Open: return FeedbackPage::tr("Open");
    case State::Done: return FeedbackPage::tr("Done");
    case State::Declined: return FeedbackPage::tr("Stays as it is");
    }
    return {};
}

QString TimeOf(const checklists::Moment& moment) {
    return QLocale().toString(QDateTime::fromSecsSinceEpoch(moment.utc.time_since_epoch().count()), QLocale::ShortFormat);
}

QString AboutOf(const feedback::Note& note) {
    QStringList all;
    for (const auto& each : note.about) {
        all << Text(each);
    }
    return all.join(QStringLiteral("; "));
}

QPixmap PictureOf(const feedback::Note& note) {
    const auto file = feedback::PictureOf(note, feedback::FeedbackIn(shared::ShopFolder()));
    const auto bytes = file.empty() ? std::nullopt : checklists::ReadFile(file);
    QPixmap picture;
    if (bytes) {
        picture.loadFromData(QByteArray::fromStdString(*bytes), "JPG");
    }
    return picture;
}

QLabel* MakeLabel(QWidget* parent) {
    auto* label = new QLabel(parent);
    label->setTextFormat(Qt::PlainText); // Other people wrote it.
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

} // namespace

FeedbackPage::FeedbackPage(QWidget* parent) : QWidget(parent) {
    auto* rows = new QVBoxLayout(this);
    auto* top = new QHBoxLayout();
    which_ = new QComboBox(this);
    which_->setObjectName(QStringLiteral("whichFeedback"));
    which_->addItems({tr("Open notes"), tr("All notes")});
    everywhere_ = new QCheckBox(tr("All instructions"), this);
    everywhere_->setObjectName(QStringLiteral("feedbackEverywhere"));
    auto* refresh = new QPushButton(tr("Refresh"), this);
    top->addWidget(which_, 1);
    top->addWidget(everywhere_);
    top->addWidget(refresh);
    rows->addLayout(top);
    problem_ = MakeLabel(this);
    problem_->setObjectName(QStringLiteral("feedbackProblem"));
    rows->addWidget(problem_);
    folder_ = new QPushButton(tr("Shop folder..."), this);
    folder_->setToolTip(tr("A folder on the network. Choose the same one in Operator on each device."));
    rows->addWidget(folder_);
    list_ = new QTreeWidget(this);
    list_->setObjectName(QStringLiteral("feedbackList"));
    list_->setRootIsDecorated(false);
    list_->setHeaderLabels({tr("Step"), tr("Note"), tr("From"), tr("State")});
    list_->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    rows->addWidget(list_, 1);

    details_ = new QWidget(this);
    auto* below = new QVBoxLayout(details_);
    below->setContentsMargins(0, 0, 0, 0);
    text_ = MakeLabel(details_);
    text_->setObjectName(QStringLiteral("feedbackText"));
    below->addWidget(text_);
    picture_ = new QPushButton(details_);
    picture_->setObjectName(QStringLiteral("feedbackPicture"));
    picture_->setFlat(true);
    picture_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed); // A chosen note must not make the panel wider.
    picture_->setIconSize(kPreview);
    picture_->setToolTip(tr("Show it large"));
    picture_->setAccessibleName(tr("The screen of the operator, with their marks"));
    below->addWidget(picture_);
    answer_ = new QLineEdit(details_);
    answer_->setObjectName(QStringLiteral("feedbackAnswer"));
    answer_->setPlaceholderText(tr("Answer to the operator, if you like"));
    below->addWidget(answer_);
    name_ = new QLineEdit(QSettings().value(kNameSetting).toString(), details_);
    name_->setObjectName(QStringLiteral("feedbackAuthor"));
    name_->setPlaceholderText(tr("Your name"));
    below->addWidget(name_);
    auto* buttons = new QHBoxLayout();
    done_ = new QPushButton(tr("Done"), details_);
    done_->setObjectName(QStringLiteral("feedbackDone"));
    done_->setToolTip(tr("You have changed the instruction."));
    decline_ = new QPushButton(tr("Leave as it is"), details_);
    decline_->setObjectName(QStringLiteral("feedbackDecline"));
    reopen_ = new QPushButton(tr("Open again"), details_);
    reopen_->setObjectName(QStringLiteral("feedbackReopen"));
    for (auto* button : {done_, decline_, reopen_}) {
        buttons->addWidget(button);
    }
    below->addLayout(buttons);
    rows->addWidget(details_);

    connect(refresh, &QPushButton::clicked, this, &FeedbackPage::Refresh);
    connect(folder_, &QPushButton::clicked, this, &FeedbackPage::ChooseFolder);
    connect(which_, &QComboBox::currentIndexChanged, this, &FeedbackPage::ShowList);
    connect(everywhere_, &QCheckBox::toggled, this, &FeedbackPage::ShowList);
    connect(list_, &QTreeWidget::currentItemChanged, this, [this] {
        answer_->clear(); // It was for the note before.
        ShowNote();
        const auto* message = Selected();
        if (const auto step = message ? StepOf(message->note) : std::nullopt) {
            emit stepWanted(*step);
        }
    });
    connect(picture_, &QPushButton::clicked, this, &FeedbackPage::ShowWhole);
    connect(done_, &QPushButton::clicked, this, [this] { Answer(State::Done); });
    connect(decline_, &QPushButton::clicked, this, [this] { Answer(State::Declined); });
    connect(reopen_, &QPushButton::clicked, this, [this] { Answer(State::Open); });
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] { Take(reading_.result()); });
    connect(&timer_, &QTimer::timeout, this, &FeedbackPage::Refresh);
    timer_.start(kEvery);
    ShowList();
    Refresh();
}

FeedbackPage::~FeedbackPage() {
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void FeedbackPage::SetProject(const core::Project* project) {
    project_ = project;
    list_->clear(); // The old selection must not lead to a step of the new project.
    ShowList();
    Refresh();
}

void FeedbackPage::ChooseFolder() {
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Shop folder"));
    if (!folder.isEmpty()) {
        shared::SetShopFolder(folder);
        Refresh();
    }
}

void FeedbackPage::Refresh() {
    const auto shop = shared::ShopFolder();
    folder_->setVisible(shop.empty());
    if (shop.empty()) {
        problem_->setText(tr("Operators send their notes through the shop folder. Choose a folder that all devices of the shop can reach."));
        problem_->show();
    } else if (!reading_.isRunning()) {
        reading_.setFuture(QtConcurrent::run([shop] {
            std::error_code problem;
            if (!std::filesystem::is_directory(shop, problem)) {
                return feedback::Found{{}, {"The shop folder cannot be reached."}};
            }
            return feedback::ReadFeedback(feedback::FeedbackIn(shop));
        }));
    }
}

void FeedbackPage::WaitUntilRead() { reading_.waitForFinished(); }

void FeedbackPage::Take(feedback::Found found) {
    QStringList problems;
    for (const auto& problem : found.problems) {
        problems << Text(problem);
    }
    problem_->setText(problems.join(QLatin1Char('\n')));
    problem_->setVisible(!problems.isEmpty());
    if (found.messages != messages_) { // Otherwise the author may be reading or writing.
        messages_ = std::move(found.messages);
        ShowList();
    }
    emit counted(static_cast<int>(std::ranges::count_if(messages_, [this](const auto& each) { return IsOfProject(each.note) && each.StateNow() == State::Open; })));
}

bool FeedbackPage::IsOfProject(const feedback::Note& note) const { return project_ && core::IsNamed(*project_, note.instruction); }

std::optional<std::size_t> FeedbackPage::StepOf(const feedback::Note& note) const {
    if (!IsOfProject(note)) {
        return std::nullopt;
    }
    const auto found = std::ranges::find(project_->steps, note.step, &core::Step::id);
    return found == project_->steps.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - project_->steps.begin()));
}

void FeedbackPage::ShowList() {
    const auto* before = Selected();
    const auto kept = before ? before->note.id : std::string();
    const QSignalBlocker quiet(list_); // Only a choice of the author goes to a step.
    list_->clear();
    shown_.clear();
    for (std::size_t i = 0; i < messages_.size(); ++i) {
        const auto& note = messages_[i].note;
        const auto state = messages_[i].StateNow();
        if ((which_->currentIndex() == 0 && state != State::Open) || (!everywhere_->isChecked() && !IsOfProject(note))) {
            continue;
        }
        shown_.push_back(i);
        const auto step = StepOf(note);
        auto where = step ? QStringLiteral("%1 %2").arg(*step + 1).arg(Text(project_->steps[*step].title))
                          : QStringLiteral("%1 %2").arg(note.stepNumber).arg(Text(note.stepTitle));
        if (!step) {
            where = IsOfProject(note) ? tr("%1 (removed)").arg(where) : tr("%1: %2").arg(Text(note.instruction), where);
        }
        auto* item = new QTreeWidgetItem(list_, {where, NameOf(note.kind), Text(note.name), NameOf(state)});
        item->setData(0, Qt::UserRole, Text(note.id));
        item->setToolTip(1, Text(note.text).toHtmlEscaped());
        if (note.id == kept) {
            list_->setCurrentItem(item);
        }
    }
    ShowNote();
}

const Message* FeedbackPage::Selected() const {
    const auto* item = list_->currentItem();
    const auto id = item ? item->data(0, Qt::UserRole).toString().toStdString() : std::string();
    const auto found = std::ranges::find_if(messages_, [&id](const auto& each) { return each.note.id == id; });
    return found == messages_.end() ? nullptr : &*found;
}

std::vector<Message> FeedbackPage::Shown() const {
    std::vector<Message> shown;
    for (const auto i : shown_) {
        shown.push_back(messages_[i]);
    }
    return shown;
}

void FeedbackPage::ShowNote() {
    const auto* message = Selected();
    details_->setVisible(message != nullptr);
    if (!message) {
        return;
    }
    const auto& note = message->note;
    QStringList lines{AboutOf(note), Text(note.text)};
    QStringList from{TimeOf(note.written), Text(note.name), Text(note.place)};
    from.removeAll(QString());
    lines << from.join(QStringLiteral(", "));
    const auto step = StepOf(note);
    if (!step || static_cast<int>(*step) + 1 != note.stepNumber || project_->steps[*step].title != note.stepTitle) {
        lines << tr("It was step %1 then, \"%2\".").arg(note.stepNumber).arg(Text(note.stepTitle));
    }
    for (const auto& answer : message->answers) {
        QStringList parts{TimeOf(answer.written), Text(answer.name), NameOf(answer.state), Text(answer.text)};
        parts.removeAll(QString());
        lines << QStringLiteral("> ") + parts.join(QStringLiteral(", "));
    }
    lines.removeAll(QString());
    text_->setText(lines.join(QLatin1Char('\n')));
    const auto picture = PictureOf(note);
    picture_->setVisible(!picture.isNull());
    picture_->setIcon(picture.isNull() ? QIcon() : QIcon(picture.scaled(kPreview * devicePixelRatio(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    const bool isOpen = message->StateNow() == State::Open;
    done_->setVisible(isOpen);
    decline_->setVisible(isOpen);
    reopen_->setVisible(!isOpen);
}

void FeedbackPage::SizePicture() {
    const int width = std::clamp(contentsRect().width() - 2 * style()->pixelMetric(QStyle::PM_LayoutLeftMargin), 1, kPreview.width());
    picture_->setIconSize(kPreview.scaled(width, kPreview.height(), Qt::KeepAspectRatio));
}

void FeedbackPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    SizePicture();
}

void FeedbackPage::ShowWhole() {
    const auto* message = Selected();
    const auto picture = message ? PictureOf(message->note) : QPixmap();
    if (picture.isNull()) {
        return;
    }
    auto* window = new QDialog(this);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setWindowTitle(tr("The screen of the operator"));
    auto* label = new QLabel(window);
    const auto most = screen()->availableSize() * 0.85;
    label->setPixmap(picture.width() > most.width() || picture.height() > most.height() ? picture.scaled(most, Qt::KeepAspectRatio, Qt::SmoothTransformation) : picture);
    (new QVBoxLayout(window))->addWidget(label);
    window->show(); // The author can go on beside it.
}

QString FeedbackPage::GiveAnswer(State state) {
    const auto* message = Selected();
    if (!message) {
        return {};
    }
    const auto now = shared::Now();
    const auto id = message->note.id;
    const feedback::Answer answer{checklists::NewFileId(now, "author"), id, state, answer_->text().trimmed().toStdString(), name_->text().trimmed().toStdString(), now};
    const auto saved = feedback::SaveAnswer(answer, feedback::FeedbackIn(shared::ShopFolder()));
    if (!saved) {
        return Text(saved.error);
    }
    QSettings().setValue(kNameSetting, name_->text().trimmed());
    answer_->clear();
    reading_.waitForFinished(); // It may have looked before the answer was there.
    Refresh();
    return {};
}

void FeedbackPage::Answer(State state) {
    if (const QString problem = GiveAnswer(state); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Not saved"), problem.toHtmlEscaped());
    }
}

} // namespace instructor::desktop
