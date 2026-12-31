// How the main window shows the notes of operators beside the steps

#include "main_window.hpp"

#include "feedback_page.hpp"
#include "step_editor.hpp"

#include <QDockWidget>
#include <QStatusBar>

namespace instructor::desktop {

void MainWindow::MakeFeedbackPanel(QDockWidget* beside) {
    auto* panel = new QDockWidget(tr("Feedback"), this);
    panel->setObjectName(QStringLiteral("feedbackPanel"));
    feedback_ = new FeedbackPage(panel);
    panel->setWidget(feedback_);
    addDockWidget(Qt::LeftDockWidgetArea, panel); // The steps are at the right, and stay in view.
    tabifyDockWidget(beside, panel);
    beside->raise();
    connect(feedback_, &FeedbackPage::stepWanted, this, [this](std::size_t step) { steps_->GoTo(step); });
    connect(feedback_, &FeedbackPage::counted, this, [this, panel](int open) {
        const bool isNew = open > openNotes_;
        const bool isShown = !notesMessage_.isEmpty() && statusBar()->currentMessage() == notesMessage_;
        const bool isChanged = open != openNotes_;
        openNotes_ = open;
        panel->setWindowTitle(open > 0 ? tr("Feedback (%1)").arg(open) : tr("Feedback"));
        if (isShown && open == 0) {
            ShowPartCount();
        } else if (isNew || (isShown && isChanged)) {
            notesMessage_ = open == 1 ? tr("1 note of an operator about this instruction is open. See Feedback at the left.")
                                      : tr("%1 notes of operators about this instruction are open. See Feedback at the left.").arg(open);
            statusBar()->showMessage(notesMessage_);
        }
    });
}

} // namespace instructor::desktop
