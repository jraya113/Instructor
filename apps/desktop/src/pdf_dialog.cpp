#include "pdf_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QSettings>

namespace instructor::desktop {

namespace {

constexpr auto kPaperSetting = "pdfPaper"; // The name of the size, as Qt has it

} // namespace

QPageSize::PageSizeId PdfDialog::PaperOf(QLocale::Territory territory) {
    switch (territory) {
    case QLocale::UnitedStates:
    case QLocale::Canada:
    case QLocale::Mexico:
    case QLocale::Philippines:
    case QLocale::PuertoRico: return QPageSize::Letter;
    default: return QPageSize::A4;
    }
}

PdfDialog::PdfDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Export as PDF"));
    auto* rows = new QFormLayout(this);
    paper_ = new QComboBox(this);
    paper_->setObjectName(QStringLiteral("pdfPaper"));
    for (const auto size : {QPageSize::A4, QPageSize::Letter}) {
        paper_->addItem(size == QPageSize::A4 ? tr("A4 (210 x 297 mm)") : tr("Letter (8.5 x 11 in)"), QPageSize::key(size));
    }
    const int last = paper_->findData(QSettings().value(kPaperSetting));
    paper_->setCurrentIndex(last >= 0 ? last : paper_->findData(QPageSize::key(PaperOf(QLocale::system().territory()))));
    rows->addRow(tr("&Paper"), paper_);

    view_ = new QComboBox(this);
    view_->setObjectName(QStringLiteral("pdfView"));
    view_->addItem(tr("As Operator opens it"), static_cast<int>(PictureView::AsOpened));
    view_->addItem(tr("As the 3D view shows it now"), static_cast<int>(PictureView::AsShown));
    view_->setToolTip(tr("The 3D view can be turned, zoomed or moved apart, and parts can be hidden in it."));
    rows->addRow(tr("&Model"), view_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Export..."));
    rows->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &PdfDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PdfDialog::reject);
}

PdfChoice PdfDialog::Choice() const {
    const auto paper = paper_->currentData().toString() == QPageSize::key(QPageSize::Letter) ? QPageSize::Letter : QPageSize::A4;
    return {paper, static_cast<PictureView>(view_->currentData().toInt())};
}

void PdfDialog::accept() {
    QSettings().setValue(kPaperSetting, paper_->currentData());
    QDialog::accept();
}

} // namespace instructor::desktop
