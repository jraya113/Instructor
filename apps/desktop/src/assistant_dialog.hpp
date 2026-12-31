#pragma once

#include <QDialog>
#include <QString>

class QCheckBox;
class QLabel;
class QListWidget;
class QPushButton;

namespace instructor::desktop {

class AssistantConnection;

/// Whether the user wants the connection to be on as soon as Author starts
[[nodiscard]] bool StartsWithAssistant();
[[nodiscard]] bool AssistantOnlyLooks();

/// Turns the connection for AI programs on and off, helps to add it to Claude, and shows what they did.
class AssistantDialog final : public QDialog {
    Q_OBJECT

public:
    AssistantDialog(AssistantConnection& connection, QWidget* parent);

signals:
    /// The user wants the last change of an AI program undone.
    void takeBackWanted();

private:
    void ShowState();
    void Toggle();
    void AddToClaude();
    void Log(const QString& tool, const QString& problem);

    AssistantConnection& connection_;
    QLabel* state_ = nullptr;
    QPushButton* toggle_ = nullptr;
    QCheckBox* lookOnly_ = nullptr;
    QCheckBox* onStart_ = nullptr;
    QListWidget* log_ = nullptr;
};

} // namespace instructor::desktop
