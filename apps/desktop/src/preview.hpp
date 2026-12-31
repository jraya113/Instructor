#pragma once

#include "instructor/core/project.hpp"
#include "preview_mode.hpp"

#include <QLocalServer>
#include <QLocalSocket>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>

#include <cstddef>

namespace instructor::desktop {

/// Shows an instruction in the real Operator, as it is now, without saving it for the user. See docs/preview.md.
class Preview : public QObject {
    Q_OBJECT

public:
    /// `program` is Operator.
    explicit Preview(QString program = OperatorBesideAuthor(), QObject* parent = nullptr);
    ~Preview() override; // Closes the window of the preview.

    /// Opens the preview at this step, counted from 0, or brings the open one up to date. Gives what went wrong, or nothing.
    [[nodiscard]] QString Show(const core::Project& project, std::size_t step, const QString& name = {});
    [[nodiscard]] bool IsOpen() const { return operator_.state() != QProcess::NotRunning; }

    [[nodiscard]] static QString OperatorBesideAuthor();

signals:
    void failed(const QString& problem); // After Show, because the program starts by itself
    void closed();

private:
    void Send();
    void AllowToComeToTheFront() const;

    QString program_;
    QTemporaryDir folder_; // For the files, and for all that the preview writes
    QLocalServer server_;
    QPointer<QLocalSocket> link_; // Null until Operator is ready
    shared::PreviewRequest request_;
    int number_ = 0; // Of the newest file
    QProcess operator_;
};

} // namespace instructor::desktop
