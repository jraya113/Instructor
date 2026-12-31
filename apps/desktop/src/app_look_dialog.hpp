#pragma once

#include "app_look.hpp"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QFontComboBox;
class QSpinBox;

namespace instructor::desktop {

class ColorButton;

/// Changes how Author looks. Every choice shows at once in the whole app, and Cancel takes it back.
class AppLookDialog final : public QDialog {
    Q_OBJECT

public:
    explicit AppLookDialog(const AppLook& look, QWidget* parent);

    [[nodiscard]] const AppLook& Look() const { return look_; }

    void done(int result) override;

private:
    void Change(const AppLook& look); // Shows it in the fields and in the app

    const AppLook before_;
    AppLook look_;
    QComboBox* scheme_ = nullptr;
    ColorButton* main_ = nullptr;
    QCheckBox* ownMain_ = nullptr;
    QCheckBox* ownFont_ = nullptr;
    QFontComboBox* font_ = nullptr;
    QSpinBox* points_ = nullptr;
};

} // namespace instructor::desktop
