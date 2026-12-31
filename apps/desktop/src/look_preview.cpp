#include "look_preview.hpp"

#include <QCoreApplication>
#include <QPainter>

#include <string_view>

namespace instructor::desktop {

namespace {

constexpr int kGap = 10;
constexpr int kRound = 8;
constexpr double kTextPixels = 14.0;

QColor ColorOf(std::string_view code) {
    return QColor(QString::fromUtf8(code.data(), static_cast<qsizetype>(code.size())));
}

QString Tr(const char* text) {
    return QCoreApplication::translate("LookPreview", text);
}

/// Draws the parts of the small screen.
class Screen {
public:
    Screen(QPainter& painter, const core::Look& look) : painter_(painter), colors_(core::ColorsOf(look)), font_(painter.font()) {
        if (!look.font.empty()) {
            font_.setFamily(QString::fromStdString(look.font));
        }
        font_.setPixelSize(static_cast<int>(kTextPixels * look.textPercent / 100.0));
        painter_.setRenderHint(QPainter::Antialiasing);
    }

    [[nodiscard]] const core::Colors& Colors() const { return colors_; }
    [[nodiscard]] int LineHeight() const { return QFontMetrics(font_).height(); }

    void Box(const QRect& place, std::string_view fill, std::string_view edge) {
        painter_.setBrush(ColorOf(fill));
        painter_.setPen(ColorOf(edge));
        painter_.drawRoundedRect(place, kRound, kRound);
    }

    void Text(const QRect& place, const QString& text, std::string_view color, bool isBold = false, int flags = Qt::AlignVCenter | Qt::TextWordWrap) {
        font_.setBold(isBold);
        painter_.setFont(font_);
        painter_.setPen(ColorOf(color));
        painter_.drawText(place, flags, text);
    }

    void Button(const QRect& place, const QString& text) {
        Box(place, colors_.accent, colors_.accent);
        Text(place, text, colors_.accentInk, true, Qt::AlignCenter);
    }

    /// A line in the list, or a note
    void Line(const QRect& place, const QString& text, std::string_view fill, std::string_view ink, bool isBold = false) {
        Box(place, fill, fill);
        Text(place.adjusted(kGap, 0, -kGap, 0), text, ink, isBold);
    }

private:
    QPainter& painter_;
    core::Colors colors_;
    QFont font_;
};

} // namespace

LookPreview::LookPreview(QWidget* parent) : QWidget(parent) {
    setMinimumSize(420, 280);
    setAccessibleName(tr("Preview"));
}

void LookPreview::Show(const core::Look& look) {
    look_ = look;
    update();
}

void LookPreview::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    Screen screen(painter, look_);
    const auto& colors = screen.Colors();
    painter.fillRect(rect(), ColorOf(colors.page));
    const int line = screen.LineHeight() + kGap;

    const QRect bar(kGap, height() - kGap - line - 2 * kGap, width() - 2 * kGap, line + 2 * kGap);
    screen.Box(bar, colors.panel, colors.line);
    const int button = width() / 4;
    screen.Button({bar.left() + kGap, bar.top() + kGap, button, line}, Tr("Previous"));
    screen.Button({bar.right() - kGap - button, bar.top() + kGap, button, line}, Tr("Next"));
    screen.Text(bar.adjusted(button + 2 * kGap, 0, -button - 2 * kGap, 0), Tr("Step 2 of 3"), colors.quiet, false, Qt::AlignCenter);

    const int above = bar.top() - 2 * kGap;
    const QRect list(kGap, kGap, width() * 2 / 5, above);
    screen.Box(list, colors.panel, colors.line);
    const auto row = [&](int i) { return QRect(list.left() + kGap, list.top() + kGap + i * (line + 4), list.width() - 2 * kGap, line); };
    screen.Line(row(0), Tr("1  Base plate"), colors.panel, colors.quiet);
    screen.Line(row(1), Tr("2  Bearing"), colors.accent, colors.accentInk);
    screen.Line(row(2), Tr("3  Shaft"), colors.panel, colors.ink);

    const QRect text(list.right() + kGap, kGap, width() - list.right() - 2 * kGap, above);
    screen.Box(text, colors.panel, colors.line);
    const auto part = [&](int top, int height) { return QRect(text.left() + kGap, text.top() + kGap + top, text.width() - 2 * kGap, height); };
    screen.Text(part(0, line), Tr("Instruction"), colors.ink, true);
    screen.Line(part(line, line), Tr("Warning: Wear gloves."), core::kWarningColor, core::kNoteInk, true);
    screen.Line(part(2 * line + 6, line), Tr("Check: It turns freely."), colors.page, colors.ink);
    screen.Text(part(3 * line + 12, 2 * line), Tr("Press the bearing into the base plate."), colors.ink);
}

} // namespace instructor::desktop
