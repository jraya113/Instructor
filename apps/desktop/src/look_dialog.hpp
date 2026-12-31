#pragma once

#include "instructor/core/look.hpp"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QFontComboBox;
class QLabel;
class QSpinBox;

namespace instructor::desktop {

class ColorButton;
class LookPreview;

/// Edits how an instruction looks on tablets, in browsers and on paper, and shows an example.
class LookDialog final : public QDialog {
    Q_OBJECT

public:
    explicit LookDialog(const core::Look& look, QWidget* parent);

    [[nodiscard]] const core::Look& Look() const { return look_; }
    /// Whether new instructions begin with this look too
    [[nodiscard]] bool IsForNewOnes() const;

private:
    /// A button for one of the colors. `name` says what it is for.
    ColorButton* MakeColor(core::ColorCode core::Look::* part, const QString& name);
    void Change(const core::Look& look); // Shows it in the fields and in the example

    core::Look look_;
    QComboBox* ready_ = nullptr;
    ColorButton* main_ = nullptr;
    ColorButton* text_ = nullptr;
    ColorButton* panel_ = nullptr;
    ColorButton* page_ = nullptr;
    QCheckBox* ownFont_ = nullptr;
    QFontComboBox* font_ = nullptr;
    QSpinBox* size_ = nullptr;
    LookPreview* preview_ = nullptr;
    QLabel* problems_ = nullptr;
    QCheckBox* forNewOnes_ = nullptr;
};

/// The look that new instructions begin with on this computer
[[nodiscard]] core::Look LookForNewInstructions();
void SetLookForNewInstructions(const core::Look& look);

} // namespace instructor::desktop
