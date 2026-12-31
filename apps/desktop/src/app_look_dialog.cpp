#include "app_look_dialog.hpp"

#include "color_button.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>

#include <algorithm>

namespace instructor::desktop {

AppLookDialog::AppLookDialog(const AppLook& look, QWidget* parent) : QDialog(parent), before_(look), look_(look) {
    setWindowTitle(tr("Look of Author"));
    auto* rows = new QFormLayout(this);
    auto* help = new QLabel(tr("This changes only this app on this computer. Instructions have a look of their own."), this);
    help->setWordWrap(true);
    rows->addRow(help);

    scheme_ = new QComboBox(this);
    scheme_->setObjectName(QStringLiteral("scheme"));
    scheme_->addItem(tr("As the system"), QString());
    for (const auto& ready : core::kReadyLooks) {
        scheme_->addItem(tr(ready.name.data()), QString::fromUtf8(ready.id.data(), static_cast<qsizetype>(ready.id.size())));
    }
    rows->addRow(tr("Colors"), scheme_);

    const auto addBeside = [this, rows](const QString& name, QCheckBox* own, QWidget* field) {
        auto* line = new QHBoxLayout();
        line->addWidget(own);
        line->addWidget(field, 1);
        rows->addRow(name, line);
    };
    ownMain_ = new QCheckBox(tr("Own"), this);
    ownMain_->setObjectName(QStringLiteral("ownMain"));
    ownMain_->setAccessibleName(tr("Own main color"));
    main_ = new ColorButton(tr("Main color"), this);
    addBeside(tr("Main color"), ownMain_, main_);
    ownFont_ = new QCheckBox(tr("Own"), this);
    ownFont_->setObjectName(QStringLiteral("ownFont"));
    ownFont_->setAccessibleName(tr("Own font"));
    font_ = new QFontComboBox(this);
    addBeside(tr("Font"), ownFont_, font_);
    points_ = new QSpinBox(this);
    points_->setObjectName(QStringLiteral("points"));
    points_->setRange(kLeastPoints, kMostPoints);
    points_->setSuffix(tr(" pt"));
    rows->addRow(tr("Text size"), points_);

    auto* end = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults, this);
    rows->addRow(end);
    connect(end, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(end, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(end->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, [this] { Change({}); });

    // Each field changes its own part.
    const auto change = [this](auto&& set) {
        AppLook wanted = look_;
        set(wanted);
        Change(wanted);
    };
    connect(scheme_, &QComboBox::currentIndexChanged, this, [this, change] { change([this](AppLook& to) { to.scheme = scheme_->currentData().toString(); }); });
    connect(ownMain_, &QCheckBox::toggled, this,
            [this, change](bool on) { change([this, on](AppLook& to) { to.main = on ? main_->text().toStdString() : core::ColorCode(); }); });
    connect(main_, &ColorButton::chosen, this, [change](const core::ColorCode& color) { change([&](AppLook& to) { to.main = color; }); });
    connect(ownFont_, &QCheckBox::toggled, this, [this, change](bool on) { change([this, on](AppLook& to) { to.font = on ? font_->currentFont().family() : QString(); }); });
    connect(font_, &QFontComboBox::currentFontChanged, this, [change](const QFont& font) { change([&](AppLook& to) { to.font = font.family(); }); });
    connect(points_, &QSpinBox::valueChanged, this, [change](int points) { change([=](AppLook& to) { to.points = points == SystemPoints() ? 0 : points; }); });
    Change(look_);
}

void AppLookDialog::Change(const AppLook& look) {
    look_ = look;
    Apply(look_);
    const QSignalBlocker blockers[]{QSignalBlocker(scheme_), QSignalBlocker(ownMain_), QSignalBlocker(ownFont_), QSignalBlocker(font_), QSignalBlocker(points_)};
    scheme_->setCurrentIndex(std::max(0, scheme_->findData(look_.scheme)));
    ownMain_->setChecked(!look_.main.empty());
    main_->setEnabled(!look_.main.empty());
    main_->Show(QApplication::palette().color(QPalette::Highlight).name().toStdString());
    ownFont_->setChecked(!look_.font.isEmpty());
    font_->setEnabled(!look_.font.isEmpty());
    font_->setCurrentFont(QApplication::font());
    points_->setValue(look_.points > 0 ? look_.points : SystemPoints());
}

void AppLookDialog::done(int result) {
    if (result == QDialog::Accepted) {
        SaveAppLook(look_);
    } else {
        Apply(before_);
    }
    QDialog::done(result);
}

} // namespace instructor::desktop
