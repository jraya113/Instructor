#include "look_dialog.hpp"

#include "color_button.hpp"
#include "look_preview.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

#include <algorithm>
#include <iterator>

namespace instructor::desktop {

namespace {

constexpr auto kNewFont = "newLook/font";
constexpr auto kNewPercent = "newLook/textPercent";
constexpr auto kNewMain = "newLook/main";
constexpr auto kNewText = "newLook/text";
constexpr auto kNewPanel = "newLook/panel";
constexpr auto kNewPage = "newLook/page";

/// Which of the ready looks has these colors. -1 for none
int ReadyLookOf(const core::Look& look) {
    const auto found = std::ranges::find_if(core::kReadyLooks, [&look](const auto& ready) { return WithColorsOf(ready, look) == look; });
    return found == core::kReadyLooks.end() ? -1 : static_cast<int>(std::distance(core::kReadyLooks.begin(), found));
}

} // namespace

LookDialog::LookDialog(const core::Look& look, QWidget* parent) : QDialog(parent), look_(look) {
    setWindowTitle(tr("Look of this instruction"));
    auto* rows = new QVBoxLayout(this);
    auto* help = new QLabel(tr("Operator, browsers and the PDF show the instruction like this. Paper stays white. "
                               "Warnings keep their colors, so that everyone knows them."), this);
    help->setWordWrap(true);
    rows->addWidget(help);
    auto* columns = new QHBoxLayout();
    rows->addLayout(columns, 1);
    auto* fields = new QFormLayout();
    columns->addLayout(fields);

    ready_ = new QComboBox(this);
    ready_->setObjectName(QStringLiteral("readyLook"));
    ready_->setPlaceholderText(tr("Own colors"));
    for (const auto& ready : core::kReadyLooks) {
        ready_->addItem(tr(ready.name.data()));
    }
    fields->addRow(tr("Colors"), ready_);
    fields->addRow(tr("Main color"), main_ = MakeColor(&core::Look::main, tr("Main color")));
    fields->addRow(tr("Text"), text_ = MakeColor(&core::Look::text, tr("Text")));
    fields->addRow(tr("Panels"), panel_ = MakeColor(&core::Look::panel, tr("Panels")));
    fields->addRow(tr("Background"), page_ = MakeColor(&core::Look::page, tr("Background")));
    ownFont_ = new QCheckBox(tr("Own font"), this);
    ownFont_->setObjectName(QStringLiteral("ownFont"));
    ownFont_->setToolTip(tr("A device that does not have this font shows its own one."));
    fields->addRow(tr("Font"), ownFont_);
    font_ = new QFontComboBox(this);
    font_->setObjectName(QStringLiteral("font"));
    fields->addRow(QString(), font_);
    size_ = new QSpinBox(this);
    size_->setObjectName(QStringLiteral("textSize"));
    size_->setRange(core::kLeastTextPercent, core::kMostTextPercent);
    size_->setSingleStep(10);
    size_->setSuffix(QStringLiteral(" %"));
    fields->addRow(tr("Text size"), size_);

    preview_ = new LookPreview(this);
    columns->addWidget(preview_, 1);
    problems_ = new QLabel(this);
    problems_->setObjectName(QStringLiteral("lookProblems"));
    problems_->setWordWrap(true);
    rows->addWidget(problems_);
    forNewOnes_ = new QCheckBox(tr("New instructions begin with this look too"), this);
    forNewOnes_->setObjectName(QStringLiteral("forNewOnes"));
    rows->addWidget(forNewOnes_);
    auto* end = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults, this);
    rows->addWidget(end);
    connect(end, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(end, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(end->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, [this] { Change({}); });

    connect(ready_, &QComboBox::activated, this, [this](int index) {
        Change(WithColorsOf(core::kReadyLooks.at(static_cast<std::size_t>(index)), look_));
    });
    const auto useFont = [this] {
        auto wanted = look_;
        wanted.font = ownFont_->isChecked() ? font_->currentFont().family().toStdString() : std::string();
        Change(wanted);
    };
    connect(ownFont_, &QCheckBox::toggled, this, useFont);
    connect(font_, &QFontComboBox::currentFontChanged, this, useFont);
    connect(size_, &QSpinBox::valueChanged, this, [this](int percent) {
        auto wanted = look_;
        wanted.textPercent = percent;
        Change(wanted);
    });
    Change(look_);
}

ColorButton* LookDialog::MakeColor(core::ColorCode core::Look::* part, const QString& name) {
    auto* button = new ColorButton(name, this);
    connect(button, &ColorButton::chosen, this, [this, part](const core::ColorCode& color) {
        auto wanted = look_;
        wanted.*part = color;
        Change(wanted);
    });
    return button;
}

void LookDialog::Change(const core::Look& look) {
    look_ = look;
    const QSignalBlocker blockers[]{QSignalBlocker(ownFont_), QSignalBlocker(font_), QSignalBlocker(size_)};
    ready_->setCurrentIndex(ReadyLookOf(look_));
    const auto colors = core::ColorsOf(look_);
    main_->Show(colors.accent);
    text_->Show(colors.ink);
    panel_->Show(colors.panel);
    page_->Show(colors.page);
    ownFont_->setChecked(!look_.font.empty());
    font_->setEnabled(!look_.font.empty());
    if (!look_.font.empty()) {
        font_->setCurrentFont(QFont(QString::fromStdString(look_.font)));
    }
    size_->setValue(look_.textPercent);
    preview_->Show(look_);
    QStringList problems;
    for (const auto& problem : core::ProblemsOf(look_)) {
        problems << tr(problem.c_str());
    }
    problems_->setText(problems.join(QLatin1Char('\n')));
}

bool LookDialog::IsForNewOnes() const {
    return forNewOnes_->isChecked();
}

core::Look LookForNewInstructions() {
    const QSettings settings;
    const auto text = [&settings](const char* name) { return settings.value(name).toString().toStdString(); };
    return core::Cleaned({text(kNewFont), settings.value(kNewPercent, core::Look().textPercent).toInt(), text(kNewMain), text(kNewText), text(kNewPanel), text(kNewPage)});
}

void SetLookForNewInstructions(const core::Look& look) {
    QSettings settings;
    const auto set = [&settings](const char* name, const std::string& value) { settings.setValue(name, QString::fromStdString(value)); };
    set(kNewFont, look.font);
    settings.setValue(kNewPercent, look.textPercent);
    set(kNewMain, look.main);
    set(kNewText, look.text);
    set(kNewPanel, look.panel);
    set(kNewPage, look.page);
}

} // namespace instructor::desktop
