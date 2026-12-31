#include "share_dialog.hpp"

#include <qrcodegen.hpp>

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QNetworkInterface>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <filesystem>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kQrSquare = 6; // Pixels
constexpr int kQrBorder = 4; // Squares, as the standard asks for

} // namespace

QImage QrCode(const QString& text, int pixelsPerSquare) {
    using qrcodegen::QrCode;
    try {
        const auto code = QrCode::encodeText(text.toUtf8().constData(), QrCode::Ecc::MEDIUM);
        const int size = code.getSize() + 2 * kQrBorder;
        QImage image(size, size, QImage::Format_RGB32);
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                image.setPixel(x, y, code.getModule(x - kQrBorder, y - kQrBorder) ? qRgb(0, 0, 0) : qRgb(255, 255, 255));
            }
        }
        return image.scaled(size * pixelsPerSquare, size * pixelsPerSquare);
    } catch (const qrcodegen::data_too_long&) {
        return {};
    }
}

QList<Network> PrivateNetworks() {
    QList<Network> networks;
    for (const auto& network : QNetworkInterface::allInterfaces()) {
        const auto flags = network.flags();
        if (!flags.testFlag(QNetworkInterface::IsRunning) || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }
        for (const auto& entry : network.addressEntries()) {
            const QString address = entry.ip().toString();
            if (share::IsPrivateAddress(address.toStdString())) {
                networks.push_back({network.humanReadableName(), address});
            }
        }
    }
    return networks;
}

ShareDialog::ShareDialog(Publish publish, NotesFrom notesFrom, const QList<Network>& networks, QWidget* parent)
    : QDialog(parent), publish_(std::move(publish)), notesFrom_(std::move(notesFrom)), networks_(new QComboBox(this)),
      takesNotes_(new QCheckBox(tr("Operators can report problems from their browsers"), this)), button_(new QPushButton(this)),
      copy_(new QPushButton(tr("Copy address"), this)), state_(new QLabel(this)), code_(new QLabel(this)) {
    setWindowTitle(tr("Share on the network"));
    for (const auto& network : networks) {
        networks_->addItem(tr("%1 (%2)").arg(network.name, network.address), network.address);
    }
    networks_->setObjectName(QStringLiteral("networks"));
    takesNotes_->setObjectName(QStringLiteral("takesNotes"));
    takesNotes_->setToolTip(tr("Their notes go to the shop folder, and you see them in Feedback. They cannot change the instruction."));
    button_->setObjectName(QStringLiteral("share"));
    state_->setObjectName(QStringLiteral("state"));
    state_->setWordWrap(true);
    state_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    code_->setAlignment(Qt::AlignCenter);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Network:"), this));
    top->addWidget(networks_, 1);
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(button_);
    bottom->addWidget(copy_);
    bottom->addStretch();
    auto* all = new QVBoxLayout(this);
    all->addLayout(top);
    all->addWidget(takesNotes_);
    all->addWidget(state_);
    all->addWidget(code_, 1);
    all->addLayout(bottom);
    setMinimumWidth(460);

    connect(button_, &QPushButton::clicked, this, [this] { server_.IsRunning() ? Stop() : Start(); });
    connect(copy_, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(address_); });
    connect(this, &QDialog::finished, this, [this] { Stop(); });
    Stop();
}

void ShareDialog::Start() {
    const QString folder = folder_.filePath(QString::number(++times_));
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const QString problem = folder_.isValid() ? publish_(folder) : tr("There is no place for temporary files.");
    QGuiApplication::restoreOverrideCursor();
    if (!problem.isEmpty()) {
        Show(problem);
        return;
    }
    share::TakeNote takeNote;
    if (takesNotes_->isChecked()) {
        const auto take = notesFrom_();
        if (!take) {
            Show(tr("Notes of operators go to the shop folder, and this computer has none yet. Choose it in Feedback at the left, or share without notes."));
            return;
        }
        takeNote = [this, take](const share::BrowserNote& note) {
            const auto problem = take(note);
            if (problem.empty()) {
                emit noteArrived();
            }
            return problem;
        };
    }
    const auto started = server_.Start(networks_->currentData().toString().toStdString(), std::filesystem::path(folder.toStdU16String()), takeNote);
    if (!started) {
        Show(QString::fromStdString(started.error));
        return;
    }
    address_ = QString::fromStdString(started.value);
    Show(tr("Shared at %1\n\nScan the code with a tablet, or type the address into a browser on the same network. Everyone who has it can "
            "read this instruction. It is shared as it is now, and until you stop or close this window. Windows may ask whether the app may "
            "use the network. Allow private networks only.")
             .arg(address_) +
         (takeNote ? tr("\n\nThey can also send you notes. You see these in Feedback.") : QString()));
}

void ShareDialog::Stop() {
    server_.Stop();
    address_.clear();
    Show(networks_->count() > 0 ? tr("Not shared. When you share, browsers on the chosen network can read this instruction with the address "
                                     "and its access code. They cannot change anything.")
                                : tr("This computer is not on a private network, so there is nobody to share with."));
}

void ShareDialog::Show(const QString& state) {
    const bool isShared = server_.IsRunning();
    state_->setText(state);
    code_->setPixmap(isShared ? QPixmap::fromImage(QrCode(address_, kQrSquare)) : QPixmap());
    button_->setText(isShared ? tr("Stop sharing") : tr("Share"));
    button_->setEnabled(networks_->count() > 0);
    copy_->setEnabled(isShared);
    networks_->setEnabled(!isShared);
    takesNotes_->setEnabled(!isShared);
}

} // namespace instructor::desktop
