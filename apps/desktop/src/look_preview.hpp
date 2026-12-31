#pragma once

#include "instructor/core/look.hpp"

#include <QWidget>

namespace instructor::desktop {

/// A small screen of Operator, drawn with the look that the author chooses.
class LookPreview final : public QWidget {
    Q_OBJECT

public:
    explicit LookPreview(QWidget* parent = nullptr);

    void Show(const core::Look& look);
    [[nodiscard]] QSize sizeHint() const override { return {560, 330}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    core::Look look_;
};

} // namespace instructor::desktop
