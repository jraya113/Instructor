#pragma once

#include <QColor>
#include <QString>

class QTextDocument;

namespace instructor::shared {

/// Puts text of the built-in manual into a document, and gives its pictures and tables a fitting size.
/// `lines` is the color of the lines in tables.
void FillManualText(QTextDocument& document, const QString& markdown, double widestPicture, const QColor& lines);

} // namespace instructor::shared
