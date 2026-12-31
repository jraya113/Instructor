#include "phone_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kQrSquare = 6; // Pixels
constexpr auto kNetworkSetting = "phoneNetwork";

std::string PageOfAuthor() {
    QFile file(QStringLiteral(":/phone/phone.html"));
    return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
}

} // namespace

PhoneDialog::PhoneDialog(share::PhonePage page, Add add, const QList<Network>& networks, QWidget* parent)
    : QDialog(parent), page_(std::move(page)), add_(std::move(add)), networks_(new QComboBox(this)), state_(new QLabel(this)),
      code_(new QLabel(this)), files_(new QListWidget(this)) {
    setWindowTitle(tr("Pictures from a phone"));
    if (page_.html.empty()) {
        page_.html = PageOfAuthor();
    }
    for (const auto& network : networks) {
        networks_->addItem(tr("%1 (%2)").arg(network.name, network.address), network.address);
    }
    // Virtual networks of other programs can come first, so the last choice counts.
    const QString last = QSettings().value(kNetworkSetting).toString();
    const auto known = std::ranges::find(networks, last, &Network::name);
    networks_->setCurrentIndex(networks.isEmpty() ? -1 : known == networks.end() ? 0 : static_cast<int>(known - networks.begin()));
    networks_->setObjectName(QStringLiteral("networks"));
    state_->setObjectName(QStringLiteral("state"));
    state_->setWordWrap(true);
    state_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    state_->setTextFormat(Qt::PlainText);
    code_->setAlignment(Qt::AlignCenter);
    files_->setObjectName(QStringLiteral("files"));
    files_->setWordWrap(true);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Network:"), this));
    top->addWidget(networks_, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto* all = new QVBoxLayout(this);
    all->addLayout(top);
    all->addWidget(state_);
    all->addWidget(code_);
    all->addWidget(files_, 1);
    all->addWidget(buttons);
    setMinimumWidth(460);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(networks_, &QComboBox::activated, this, [this, networks](int index) {
        QSettings().setValue(kNetworkSetting, networks.at(index).name);
        Start();
    });
    connect(this, &QDialog::finished, this, [this] { Stop(); });
    Start();
}

PhoneDialog::~PhoneDialog() {
    inbox_.Stop(); // Before the list of files goes away
}

void PhoneDialog::Start() {
    Stop();
    if (networks_->count() == 0) {
        state_->setText(tr("This computer is not on a private network, so a phone cannot reach it."));
        return;
    }
    if (!folder_.isValid()) {
        state_->setText(tr("There is no place for temporary files."));
        return;
    }
    const auto receive = [this](share::PhoneFile file) {
        {
            const std::scoped_lock lock(guard_);
            arrived_.push_back(std::move(file));
        }
        QMetaObject::invokeMethod(this, &PhoneDialog::TakeIn, Qt::QueuedConnection);
    };
    const auto started = inbox_.Start(networks_->currentData().toString().toStdString(), page_, std::filesystem::path(folder_.path().toStdU16String()), receive);
    if (!started) {
        state_->setText(QString::fromStdString(started.error));
        return;
    }
    address_ = QString::fromStdString(started.value);
    code_->setPixmap(QPixmap::fromImage(QrCode(address_, kQrSquare)));
    state_->setText(tr("Scan the code with the camera of a phone in the same Wi-Fi, or open this address there:\n%1\n\nThen take pictures and videos "
                       "for any step. They arrive here at once. Windows may ask whether the app may use the network. Allow private networks only.")
                        .arg(address_));
}

void PhoneDialog::Stop() {
    inbox_.Stop();
    address_.clear();
    code_->clear();
    TakeIn(); // The phone was told that these have arrived.
}

void PhoneDialog::TakeIn() {
    std::vector<share::PhoneFile> files;
    {
        const std::scoped_lock lock(guard_);
        files.swap(arrived_);
    }
    for (const auto& file : files) {
        const QString path = QString::fromStdU16String(file.path.u16string());
        const QString problem = add_(QString::fromStdString(file.step), path);
        const QString step = NameOf(file.step);
        files_->addItem(problem.isEmpty() ? tr("Added to %1").arg(step) : tr("Not added to %1: %2").arg(step, problem));
        files_->scrollToBottom();
        QFile::remove(path); // The project has it now.
    }
}

QString PhoneDialog::NameOf(const std::string& stepId) const {
    const auto step = std::ranges::find(page_.steps, stepId, &share::PhoneStep::id);
    return step == page_.steps.end() ? QString() : QString::fromStdString(step->name);
}

} // namespace instructor::desktop
