#pragma once

#include <QDialog>
#include <QLocale>
#include <QPageSize>

class QComboBox;

namespace instructor::desktop {

/// From where pictures show the model, and how much of it
enum class PictureView {
    AsOpened, // As Operator opens it: whole, from the front, right and top
    AsShown,  // As the view of Author is now: turned, moved apart, and without the parts that are hidden there
};

struct PdfChoice {
    QPageSize::PageSizeId paper = QPageSize::A4;
    PictureView view = PictureView::AsOpened;
};

/// Asks for the paper and the view of the model before the export as PDF. It remembers the paper. It always begins
/// with the view of Operator, so that a model that was turned by accident does not get into the PDF.
class PdfDialog final : public QDialog {
    Q_OBJECT

public:
    explicit PdfDialog(QWidget* parent);

    [[nodiscard]] PdfChoice Choice() const;
    void accept() override;

    /// Letter where most printers have it, and A4 elsewhere
    [[nodiscard]] static QPageSize::PageSizeId PaperOf(QLocale::Territory territory);

private:
    QComboBox* paper_ = nullptr;
    QComboBox* view_ = nullptr;
};

} // namespace instructor::desktop
