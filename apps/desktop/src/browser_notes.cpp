#include "browser_notes.hpp"

#include "instructor/checklists/files.hpp"
#include "shop_place.hpp"

#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QImageReader>
#include <QObject>

#include <algorithm>
#include <memory>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kLongestSide = 1600; // Pixels, as feedback.js makes it
constexpr int kQuality = 85;       // Of the JPEG file
constexpr std::chrono::seconds kEvery{20}; // Between two looks into the shop folder

/// Draws the picture anew, so that only a real one of the right size gets into the shop folder. Empty when it is none.
std::string DrawnAnew(const std::string& jpeg) {
    QByteArray sent = QByteArray::fromStdString(jpeg);
    QBuffer from(&sent);
    QImageReader reader(&from, "JPG");
    if (std::max(reader.size().width(), reader.size().height()) > kLongestSide) {
        return {};
    }
    const QImage picture = reader.read();
    QByteArray bytes;
    QBuffer to(&bytes);
    if (picture.isNull() || !to.open(QIODevice::WriteOnly) || !picture.save(&to, "JPG", kQuality)) {
        return {};
    }
    return bytes.toStdString();
}

} // namespace

BrowserNotes::BrowserNotes(const core::Project& project, std::filesystem::path feedback)
    : title_(project.title), model_(project.model.name), stations_(project.stations), feedback_(std::move(feedback)) {
    for (const auto& step : project.steps) {
        steps_.push_back({step.id, step.title});
    }
}

std::string BrowserNotes::PlaceOf(const share::BrowserNote& sent) const {
    const auto station = std::ranges::find(stations_, sent.station, &core::Station::id);
    if (station == stations_.end()) {
        return {};
    }
    const auto place = std::ranges::find(station->places, sent.place, &core::Place::id);
    return place == station->places.end() ? station->name : station->name + ", " + place->name;
}

core::Result<std::string> BrowserNotes::Take(const share::BrowserNote& sent) {
    using Out = core::Result<std::string>;
    const auto kind = feedback::KindNamed(sent.kind);
    const auto step = std::ranges::find(steps_, sent.step, &Step::id);
    if (!kind || step == steps_.end()) {
        return Out::Failure(QObject::tr("The author has shared this instruction anew. Load this page again.").toStdString());
    }
    if (sent.text.empty() && sent.about.empty() && sent.picture.empty()) {
        return Out::Failure(QObject::tr("The note is empty.").toStdString());
    }
    const auto picture = sent.picture.empty() ? std::string() : DrawnAnew(sent.picture);
    if (picture.empty() != sent.picture.empty()) {
        return Out::Failure(QObject::tr("The picture did not arrive whole. Send it again.").toStdString());
    }
    feedback::Note note;
    note.written = shared::Now();
    note.id = checklists::NewFileId(note.written, "browser");
    note.kind = *kind;
    note.text = sent.text;
    note.about = sent.about;
    note.name = sent.name;
    note.instruction = title_; // What the browser cannot get wrong comes from here.
    note.step = step->id;
    note.stepTitle = step->title;
    note.stepNumber = static_cast<int>(step - steps_.begin()) + 1;
    note.place = PlaceOf(sent);
    auto id = note.id;
    const auto saved = feedback::SaveNote(std::move(note), picture, feedback_);
    return saved ? Out::Success(std::move(id)) : Out::Failure(saved.error);
}

void BrowserNotes::ReadAgain() {
    {
        const std::scoped_lock lock(mutex_);
        if (isReading_ || std::chrono::steady_clock::now() < next_) {
            return;
        }
        isReading_ = true;
    }
    auto found = feedback::ReadFeedback(feedback_);
    std::erase_if(found.messages, [this](const auto& each) {
        const bool isOfThis = each.note.instruction == title_ || each.note.instruction == model_;
        return !isOfThis || !each.IsForOperators(shared::Now());
    });
    const std::scoped_lock lock(mutex_);
    known_ = std::move(found.messages);
    next_ = std::chrono::steady_clock::now() + kEvery;
    isReading_ = false;
}

std::vector<share::NoteState> BrowserNotes::Find(const std::vector<std::string>& ids) {
    ReadAgain();
    const std::scoped_lock lock(mutex_);
    std::vector<share::NoteState> all;
    for (const auto& message : known_) {
        const auto& note = message.note;
        if (std::ranges::find(ids, note.id) != ids.end()) {
            all.push_back({note.id, std::string(feedback::NameOfKind(note.kind)), note.text, note.about, note.step,
                           std::string(feedback::NameOfState(message.StateNow())), message.answers.empty() ? std::string() : message.answers.back().text});
        }
    }
    return all;
}

share::NoteKeeper KeeperOf(const core::Project& project, const std::filesystem::path& feedback) {
    const auto notes = std::make_shared<BrowserNotes>(project, feedback);
    return {[notes](const auto& sent) { return notes->Take(sent); }, [notes](const auto& ids) { return notes->Find(ids); }};
}

} // namespace instructor::desktop
