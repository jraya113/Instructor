#include "preview_link.hpp"

#include <QDir>
#include <QUrl>

#include <utility>

namespace instructor::tablet {

PreviewLink::PreviewLink(QObject* parent) : QObject(parent) {
    if (!IsActive()) {
        return;
    }
    connect(&author_, &QLocalSocket::readyRead, this, &PreviewLink::Read);
    connect(&author_, &QLocalSocket::disconnected, this, &PreviewLink::authorLeft);
    connect(&author_, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError problem) {
        if (problem != QLocalSocket::PeerClosedError) { // That one also disconnects.
            emit authorLeft();
        }
    });
    // Queued, so that the screen is there before the first answer.
    QMetaObject::invokeMethod(this, [this] { author_.connectToServer(shared::PreviewSocketOf(shared::PreviewFolder()), QIODevice::ReadOnly); }, Qt::QueuedConnection);
}

PreviewLink::~PreviewLink() { author_.disconnect(this); }

void PreviewLink::SetPlayer(Player* player) {
    if (player_ == player) {
        return;
    }
    if (player_) {
        player_->disconnect(this);
    }
    player_ = player;
    if (player && IsActive()) {
        connect(player, &Player::busyChanged, this, [this] {
            if (!player_->IsBusy()) {
                ShowStep();
                OpenNewest();
            }
        });
    }
    emit playerChanged();
}

void PreviewLink::SetChecklists(ChecklistRunner* checklists) {
    if (checklists_ != checklists) {
        checklists_ = checklists;
        emit checklistsChanged();
    }
}

void PreviewLink::Read() {
    while (author_.canReadLine()) {
        if (auto request = shared::PreviewRequestFrom(author_.readLine())) {
            waiting_ = std::move(request);
        }
    }
    if (waiting_) {
        emit requested();
        OpenNewest();
    }
}

void PreviewLink::OpenNewest() {
    if (waiting_ && player_ && !player_->IsBusy()) {
        const auto request = *std::exchange(waiting_, std::nullopt);
        player_->open(QUrl::fromLocalFile(QDir(shared::PreviewFolder()).filePath(request.file)), request.name);
        step_ = request.step; // After open, which says that it is busy, and for a small file that can be over already.
    }
}

void PreviewLink::ShowStep() {
    const auto step = std::exchange(step_, std::nullopt);
    if (!step || !player_->Problem().isEmpty()) {
        return;
    }
    player_->StartAt(*step);
    if (checklists_ && *step > 1) {
        checklists_->close(); // Whoever is at this step has filled in those before the unit.
    }
}

} // namespace instructor::tablet
