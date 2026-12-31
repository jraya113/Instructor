#include "feedback_box.hpp"

#include "instructor/checklists/files.hpp"
#include "instructor/core/model.hpp"
#include "shop_place.hpp"

#include <QBuffer>
#include <QDateTime>
#include <QLocale>
#include <QQuickWindow>
#include <QVariantMap>
#include <QtConcurrentRun>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace instructor::tablet {

using feedback::Kind;
using feedback::State;

namespace {

constexpr int kEvery = 2 * 60 * 1000;     // Milliseconds between two looks into the shop folder
constexpr int kResultTime = 8 * 1000;     // Milliseconds
constexpr int kWidest = 1600;             // Pixels of the picture
constexpr int kQuality = 85;              // Of the JPEG file
constexpr std::chrono::days kAnswered{7}; // How long an answered note stays on its step

// FeedbackView.qml and OperatorNotes.qml use these names.
constexpr std::array kKinds{std::pair{Kind::Wrong, "wrong"},       std::pair{Kind::Order, "order"}, std::pair{Kind::Tool, "tool"},
                            std::pair{Kind::Fastener, "fastener"}, std::pair{Kind::Part, "part"},   std::pair{Kind::Unclear, "unclear"},
                            std::pair{Kind::Idea, "idea"}};

QString NameOf(Kind kind) {
    const auto found = std::ranges::find(kKinds, kind, &decltype(kKinds)::value_type::first);
    return found == kKinds.end() ? QString() : QString::fromLatin1(found->second);
}

std::optional<Kind> KindOf(const QString& name) {
    const auto found = std::ranges::find_if(kKinds, [&name](const auto& each) { return name == QLatin1String(each.second); });
    return found == kKinds.end() ? std::nullopt : std::optional(found->first);
}

QString NameOf(State state) {
    switch (state) {
    case State::Open: return QStringLiteral("open");
    case State::Done: return QStringLiteral("done");
    case State::Declined: return QStringLiteral("declined");
    }
    return {};
}

QString Joined(const std::string& one, const std::string& other) {
    return QString::fromStdString(other.empty() ? one : one + ", " + other);
}

std::string JpegOf(const QImage& image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (image.isNull() || !buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "JPG", kQuality)) {
        return {};
    }
    return bytes.toStdString();
}

QString DayOf(const checklists::Moment& moment) {
    return QLocale().toString(QDateTime::fromSecsSinceEpoch(moment.utc.time_since_epoch().count()).date(), QLocale::ShortFormat);
}

std::filesystem::path NotesOfDevice() { return feedback::FeedbackIn(shared::DeviceFolder()); }

} // namespace

FeedbackBox::FeedbackBox(QObject* parent) : QObject(parent) {
    connect(&exchanging_, &QFutureWatcherBase::finished, this, [this] { Finish(exchanging_.result()); });
    connect(&timer_, &QTimer::timeout, this, &FeedbackBox::refresh);
    timer_.start(kEvery);
    forget_.setSingleShot(true);
    connect(&forget_, &QTimer::timeout, this, [this] { SetResult({}); });
    refresh();
}

FeedbackBox::~FeedbackBox() {
    exchanging_.disconnect(this);
    exchanging_.waitForFinished();
}

void FeedbackBox::SetPlayer(Player* player) {
    if (player_ == player) {
        return;
    }
    player_ = player;
    if (player) {
        connect(player, &Player::stepChanged, this, &FeedbackBox::notesChanged);
        connect(player, &Player::projectChanged, this, [this] {
            Close(); // The picture is of another instruction or place.
            emit notesChanged();
        });
    }
    emit playerChanged();
    emit notesChanged();
}

bool FeedbackBox::HasShop() const { return !shared::ShopFolder().empty(); }

FeedbackBox::Exchange FeedbackBox::ExchangeWith(const std::filesystem::path& shop, const std::filesystem::path& device) {
    Exchange found;
    std::error_code problem;
    found.isReached = !shop.empty() && std::filesystem::is_directory(shop, problem);
    if (found.isReached) {
        found.problem = feedback::DeliverNotes(device, feedback::FeedbackIn(shop)).error;
        found.shop = feedback::ReadFeedback(feedback::FeedbackIn(shop));
    }
    found.device = feedback::ReadFeedback(device);
    return found;
}

void FeedbackBox::refresh() {
    emit shopChanged();
    again_ = exchanging_.isRunning(); // It can have looked before the newest note was there.
    if (!again_) {
        exchanging_.setFuture(QtConcurrent::run([shop = shared::ShopFolder(), device = NotesOfDevice()] { return ExchangeWith(shop, device); }));
    }
}

void FeedbackBox::WaitUntilRead() { exchanging_.waitForFinished(); }

void FeedbackBox::Finish(const Exchange& exchange) {
    if (again_) {
        refresh();
        return;
    }
    const bool keepsShop = !exchange.isReached && HasShop(); // The network is away for now.
    auto shop = keepsShop ? std::move(last_.shop) : exchange.shop;
    last_ = exchange;
    last_.shop = std::move(shop);
    emit notesChanged();
    if (std::exchange(tellsResult_, false)) {
        if (!exchange.problem.empty()) {
            SetResult(tr("The note is kept on this device. %1").arg(QString::fromStdString(exchange.problem)));
        } else if (exchange.isReached) {
            SetResult(tr("Sent to the author."));
        } else {
            SetResult(HasShop() ? tr("The note is kept on this device, and is sent when the shop folder can be reached.")
                                : tr("The note is kept on this device until someone chooses the shop folder."));
        }
    }
}

void FeedbackBox::begin(QQuickItem* item) {
    const auto step = player_ && player_->Project() ? player_->Position() : 0;
    if (isOpen_ || !player_ || player_->Count() == 0 || step >= player_->Project()->steps.size() || !item || !item->window()) {
        return;
    }
    screen_ = item->window()->grabWindow();
    screen_.setDevicePixelRatio(1.0);
    if (screen_.width() > kWidest) {
        screen_ = screen_.scaledToWidth(kWidest, Qt::SmoothTransformation);
    }
    things_.clear();
    const auto& project = *player_->Project();
    for (const auto& tool : project.steps[step].tools) {
        addThing(Joined(tool.name, tool.setting));
    }
    for (const auto& fastener : project.steps[step].fasteners) {
        addThing(Joined(fastener.name, fastener.size));
    }
    for (const auto& id : project.steps[step].parts) {
        if (const auto* part = core::FindNode(project.model, id)) {
            addThing(QString::fromStdString(part->name));
        }
    }
    SetProblem({});
    SetResult({});
    isOpen_ = true;
    emit openChanged();
    emit thingsChanged();
}

void FeedbackBox::addThing(const QString& name) {
    if (!name.isEmpty() && !things_.contains(name)) {
        things_ << name;
        emit thingsChanged();
    }
}

bool FeedbackBox::send(const QString& kind, const QString& text, const QStringList& about, const QString& name, MarkedPicture* picture) {
    if (!isOpen_ || !player_ || !player_->Project() || player_->Position() >= player_->Project()->steps.size()) {
        return false;
    }
    const auto chosen = KindOf(kind);
    if (!chosen) {
        SetProblem(tr("Choose first what is the matter."));
        return false;
    }
    if (text.trimmed().isEmpty() && about.isEmpty() && (!picture || picture->Marks() == 0)) {
        SetProblem(tr("Mark what you mean on the picture, choose it from the list, or describe it."));
        return false;
    }
    const auto& project = *player_->Project();
    const auto& step = project.steps[player_->Position()];
    feedback::Note note;
    note.written = shared::Now();
    note.id = checklists::NewFileId(note.written, player_->Station().toStdString());
    note.kind = *chosen;
    note.text = text.trimmed().toStdString();
    for (const auto& each : about) {
        note.about.push_back(each.toStdString());
    }
    note.name = name.trimmed().toStdString();
    note.instruction = project.title;
    note.step = step.id;
    note.stepTitle = step.title;
    note.stepNumber = static_cast<int>(player_->Position()) + 1;
    note.place = player_->Station().isEmpty() ? std::string() : player_->PlaceName().toStdString();
    // On the device first, so that a slow or missing network never holds up the work.
    const auto saved = feedback::SaveNote(std::move(note), JpegOf(picture ? picture->Drawn() : screen_), NotesOfDevice());
    if (!saved) {
        SetProblem(QString::fromStdString(saved.error));
        return false;
    }
    name_ = name.trimmed();
    tellsResult_ = true;
    Close();
    refresh();
    return true;
}

void FeedbackBox::cancel() { Close(); }

void FeedbackBox::Close() {
    if (isOpen_) {
        isOpen_ = false;
        screen_ = {};
        SetProblem({});
        emit openChanged();
    }
}

void FeedbackBox::AddNotes(const std::vector<feedback::Message>& messages, bool waits, QVariantList& all) const {
    const auto project = player_ ? player_->Project() : nullptr;
    if (!project || player_->Position() >= project->steps.size()) {
        return;
    }
    const auto& step = project->steps[player_->Position()].id;
    const auto now = shared::Now().utc;
    for (const auto& message : messages) {
        const auto& note = message.note;
        const bool isOld = message.StateNow() != State::Open && now - message.answers.back().written.utc > kAnswered;
        if (note.instruction != project->title || note.step != step || isOld) {
            continue;
        }
        QStringList about;
        for (const auto& each : note.about) {
            about << QString::fromStdString(each);
        }
        all << QVariantMap{{QStringLiteral("kind"), NameOf(note.kind)},
                           {QStringLiteral("text"), QString::fromStdString(note.text)},
                           {QStringLiteral("about"), about.join(QStringLiteral("; "))},
                           {QStringLiteral("name"), QString::fromStdString(note.name)},
                           {QStringLiteral("day"), DayOf(note.written)},
                           {QStringLiteral("state"), NameOf(message.StateNow())},
                           {QStringLiteral("answer"), message.answers.empty() ? QString() : QString::fromStdString(message.answers.back().text)},
                           {QStringLiteral("waits"), waits}};
    }
}

QVariantList FeedbackBox::Notes() const {
    QVariantList all;
    AddNotes(last_.device.messages, true, all);
    AddNotes(last_.shop.messages, false, all);
    return all;
}

void FeedbackBox::SetProblem(const QString& problem) {
    if (problem_ != problem) {
        problem_ = problem;
        emit problemChanged();
    }
}

void FeedbackBox::SetResult(const QString& result) {
    if (result_ != result) {
        result_ = result;
        emit resultChanged();
    }
    if (!result.isEmpty()) {
        forget_.start(kResultTime);
    }
}

} // namespace instructor::tablet
