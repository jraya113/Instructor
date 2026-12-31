#pragma once

#include "instructor/core/project.hpp"

#include <QColor>
#include <QImage>
#include <QRectF>
#include <QString>

#include <cstddef>
#include <string>
#include <vector>

class QPainter;
class QTextDocument;

namespace instructor::desktop {

// The look of a sheet, in its own units. A sheet is 1920 of them wide.
inline constexpr int kSheetWidth = 1920;
inline constexpr int kSheetMargin = 40;
inline constexpr int kSheetViewWidth = 1180;
inline constexpr int kSheetTextWidth = kSheetWidth - kSheetViewWidth - 3 * kSheetMargin;

/// What the look of an instruction means on paper
struct SheetLook {
    QString font;           // Empty for that of the system
    double textScale = 1.0; // Of the usual size
    QColor ink;
    QColor title;
};
[[nodiscard]] SheetLook SheetLookOf(const core::Look& look);

/// Such as "2 x Hex bit, 5 mm", for HTML. Empty texts are left out.
[[nodiscard]] QString Counted(int count, const std::vector<std::string>& texts);

/// A colored box that says which parts the model does not show. Empty when it shows all.
[[nodiscard]] QString NotShownHtml(const core::Project& project);

/// Makes a document look like a sheet. Its text is as wide as the column beside the model, or as wide as given.
void StyleSheetText(QTextDocument& document, const SheetLook& look, int width = kSheetTextWidth);
/// Writes what to do in the step at `position`, the new parts, those that it hides, and what is needed, into the document.
void WriteStepText(const core::Project& project, std::size_t position, QTextDocument& document);
/// Draws the part of the document that is in `part`, with its corner where the painter is.
void DrawSheetText(QPainter& painter, const QTextDocument& document, const SheetLook& look, const QRectF& part);
/// Draws a title with a line under it, and gives how high both are.
int DrawSheetTitle(QPainter& painter, const SheetLook& look, const QString& title, const QString& under);

/// A picture of a whole step, for a print or an e-mail: `view` with the model on the left, and on the right what to do,
/// what is needed, and the pictures of the step. It is as high as the text needs. `name` is that of the instruction.
[[nodiscard]] QImage MakeStepSheet(const core::Project& project, std::size_t position, const QImage& view, const QString& name);

} // namespace instructor::desktop
