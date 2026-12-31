#pragma once

#include "drawing_pages.hpp"

#include <QDialog>

#include <string>

class QLabel;
class QPushButton;

namespace instructor::desktop {

/// Shows a drawing. The author chooses the page that the step begins with.
class DrawingDialog final : public QDialog {
    Q_OBJECT

public:
    DrawingDialog(const std::string& file, int page, QWidget* parent);

    [[nodiscard]] int Page() const { return page_; }
    void ShowPage(int page);

private:
    void Zoom(double factor);
    void Draw();

    shared::DrawingPages pages_;
    int page_ = 1;
    double zoom_ = 1.0;
    QLabel* paper_ = nullptr;
    QLabel* number_ = nullptr;
    QPushButton* previous_ = nullptr;
    QPushButton* next_ = nullptr;
};

} // namespace instructor::desktop
