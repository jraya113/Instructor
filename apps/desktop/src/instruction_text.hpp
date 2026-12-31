#pragma once

#include <QApplication>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QPlainTextEdit>

namespace instructor::desktop {

/// The field for what to do in a step. A triple click selects all of it, because it is one short text. Qt would take only
/// the paragraph.
class InstructionText final : public QPlainTextEdit {
public:
    using QPlainTextEdit::QPlainTextEdit;

protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override {
        QPlainTextEdit::mouseDoubleClickEvent(event);
        sinceDouble_.start();
        place_ = event->position();
    }
    void mousePressEvent(QMouseEvent* event) override {
        const bool isThird = event->button() == Qt::LeftButton && sinceDouble_.isValid() && sinceDouble_.elapsed() < QApplication::doubleClickInterval() &&
                             (event->position() - place_).manhattanLength() < QApplication::startDragDistance();
        sinceDouble_.invalidate();
        if (isThird) {
            selectAll();
            event->accept();
        } else {
            QPlainTextEdit::mousePressEvent(event);
        }
    }

private:
    QElapsedTimer sinceDouble_; // The last double click
    QPointF place_;
};

} // namespace instructor::desktop
