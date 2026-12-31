#pragma once

#include "instructor/core/look.hpp"

#include <QPushButton>

namespace instructor::desktop {

/// A button that shows a color, and lets the user choose another one.
class ColorButton final : public QPushButton {
    Q_OBJECT

public:
    explicit ColorButton(const QString& name, QWidget* parent = nullptr);

    void Show(const core::ColorCode& color);

signals:
    void chosen(const instructor::core::ColorCode& color);

private:
    void Choose();

    core::ColorCode color_;
};

} // namespace instructor::desktop
