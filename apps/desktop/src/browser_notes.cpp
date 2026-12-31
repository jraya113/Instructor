#include "browser_notes.hpp"

#include "instructor/checklists/files.hpp"
#include "instructor/feedback/feedback.hpp"
#include "shop_place.hpp"

#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QImageReader>
#include <QObject>

#include <algorithm>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kLongestSide = 1600; // Pixels, as feedback.js makes it
constexpr int kQuality = 85;       // Of the JPEG file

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
    : title_(project.title), stations_(project.stations), feedback_(std::move(feedback)) {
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

std::string BrowserNotes::operator()(const share::BrowserNote& sent) const {
    const auto kind = feedback::KindNamed(sent.kind);
    const auto step = std::ranges::find(steps_, sent.step, &Step::id);
    if (!kind || step == steps_.end()) {
        return QObject::tr("The author has shared this instruction anew. Load this page again.").toStdString();
    }
    if (sent.text.empty() && sent.about.empty() && sent.picture.empty()) {
        return QObject::tr("The note is empty.").toStdString();
    }
    const auto picture = sent.picture.empty() ? std::string() : DrawnAnew(sent.picture);
    if (picture.empty() != sent.picture.empty()) {
        return QObject::tr("The picture did not arrive whole. Send it again.").toStdString();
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
    return feedback::SaveNote(std::move(note), picture, feedback_).error;
}

} // namespace instructor::desktop
