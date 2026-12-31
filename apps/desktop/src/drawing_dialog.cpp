#include "drawing_dialog.hpp"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace instructor::desktop {

namespace {

constexpr int kSide = 1000; // Points of the screen for the longer side of a page, without zoom
constexpr double kZoomStep = 1.25;
constexpr double kMostZoom = 6.0;

} // namespace

DrawingDialog::DrawingDialog(const std::string& file, int page, QWidget* parent) : QDialog(parent), pages_(file) {
    setWindowTitle(tr("Drawing"));
    resize(1100, 850);
    auto* rows = new QVBoxLayout(this);
    paper_ = new QLabel(this);
    paper_->setAlignment(Qt::AlignCenter);
    auto* scroll = new QScrollArea(this);
    scroll->setWidget(paper_);
    scroll->setWidgetResizable(true);
    rows->addWidget(scroll, 1);

    auto* bar = new QHBoxLayout();
    previous_ = new QPushButton(tr("Previous page"), this);
    next_ = new QPushButton(tr("Next page"), this);
    next_->setObjectName(QStringLiteral("nextPage"));
    number_ = new QLabel(this);
    auto* closer = new QPushButton(tr("Zoom in"), this);
    auto* away = new QPushButton(tr("Zoom out"), this);
    for (auto* widget : std::initializer_list<QWidget*>{previous_, number_, next_, closer, away}) {
        bar->addWidget(widget);
    }
    bar->addStretch();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (pages_.Count() > 1) {
        buttons->addButton(tr("The step begins with this page"), QDialogButtonBox::AcceptRole);
    }
    bar->addWidget(buttons);
    rows->addLayout(bar);

    connect(previous_, &QPushButton::clicked, this, [this] { ShowPage(page_ - 1); });
    connect(next_, &QPushButton::clicked, this, [this] { ShowPage(page_ + 1); });
    connect(closer, &QPushButton::clicked, this, [this] { Zoom(kZoomStep); });
    connect(away, &QPushButton::clicked, this, [this] { Zoom(1.0 / kZoomStep); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    ShowPage(page);
}

void DrawingDialog::ShowPage(int page) {
    page_ = std::clamp(page, 1, std::max(1, pages_.Count()));
    previous_->setEnabled(page_ > 1);
    next_->setEnabled(page_ < pages_.Count());
    number_->setText(tr("Page %1 of %2").arg(page_).arg(pages_.Count()));
    Draw();
}

void DrawingDialog::Zoom(double factor) {
    zoom_ = std::clamp(zoom_ * factor, 1.0 / kMostZoom, kMostZoom);
    Draw();
}

void DrawingDialog::Draw() {
    const double pixels = devicePixelRatioF(); // Sharp on screens with small pixels
    auto page = QPixmap::fromImage(pages_.Render(page_, static_cast<int>(std::lround(kSide * zoom_ * pixels))));
    page.setDevicePixelRatio(pixels);
    paper_->setPixmap(page);
}

} // namespace instructor::desktop
