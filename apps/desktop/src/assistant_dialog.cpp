#include "assistant_dialog.hpp"

#include "assistant_connection.hpp"

#include <QCheckBox>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTime>
#include <QUrl>
#include <QVBoxLayout>

namespace instructor::desktop {

namespace {

const QString kOnStart = QStringLiteral("assistant/onStart");
const QString kLookOnly = QStringLiteral("assistant/lookOnly");
constexpr int kMostLines = 500;

/// A file that is installed beside Author
QString Beside(const QString& name) {
    return QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + QLatin1Char('/') + name);
}

/// For Claude Code and, after the two dashes, for every other program that starts MCP servers
QString Command() {
#ifdef Q_OS_WIN
    const QString program = Beside(QStringLiteral("instructor-connect.exe"));
#else
    const QString program = Beside(QStringLiteral("instructor-connect"));
#endif
    return QStringLiteral("claude mcp add --scope user spark-assembler -- \"%1\"").arg(program);
}

QLabel* Text(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

} // namespace

bool StartsWithAssistant() {
    return QSettings().value(kOnStart, false).toBool();
}

bool AssistantOnlyLooks() {
    return QSettings().value(kLookOnly, false).toBool();
}

AssistantDialog::AssistantDialog(AssistantConnection& connection, QWidget* parent) : QDialog(parent), connection_(connection) {
    setWindowTitle(tr("Connect an AI program"));
    setObjectName(QStringLiteral("assistantDialog"));
    resize(620, 640);
    auto* rows = new QVBoxLayout(this);
    rows->addWidget(Text(tr("An AI program such as Claude can take the model that is open in Spark3D, Alibre or Inventor, look at it here, and write the first draft of the steps. "
                            "You check and correct them. The AI program sends what it reads, such as names of parts and pictures of the model, to its maker."), this));

    auto* first = new QGroupBox(tr("1. Turn the connection on"), this);
    auto* firstRows = new QVBoxLayout(first);
    auto* bar = new QHBoxLayout();
    state_ = new QLabel(first);
    state_->setObjectName(QStringLiteral("assistantState"));
    toggle_ = new QPushButton(first);
    toggle_->setObjectName(QStringLiteral("assistantToggle"));
    bar->addWidget(state_, 1);
    bar->addWidget(toggle_);
    firstRows->addLayout(bar);
    onStart_ = new QCheckBox(tr("Turn it on when Author starts"), first);
    onStart_->setChecked(StartsWithAssistant());
    lookOnly_ = new QCheckBox(tr("Only look, change nothing"), first);
    lookOnly_->setObjectName(QStringLiteral("assistantLookOnly"));
    lookOnly_->setChecked(AssistantOnlyLooks());
    firstRows->addWidget(onStart_);
    firstRows->addWidget(lookOnly_);
    rows->addWidget(first);

    auto* second = new QGroupBox(tr("2. Add Spark Assembler to the AI program, once"), this);
    auto* secondRows = new QVBoxLayout(second);
    auto* add = new QPushButton(tr("Add to the Claude desktop app..."), second);
    add->setObjectName(QStringLiteral("addToClaude"));
    secondRows->addWidget(add, 0, Qt::AlignLeft);
    secondRows->addWidget(Text(tr("For Claude Code, run this command. Other AI programs need only the path at its end."), second));
    auto* command = new QLineEdit(Command(), second);
    command->setReadOnly(true);
    command->setCursorPosition(0);
    auto* copy = new QPushButton(tr("Copy"), second);
    auto* commandRow = new QHBoxLayout();
    commandRow->addWidget(command, 1);
    commandRow->addWidget(copy);
    secondRows->addLayout(commandRow);
    rows->addWidget(second);

    auto* third = new QGroupBox(tr("3. Ask it, for example"), this);
    auto* example = Text(tr("\"Get the model from Spark3D into Spark Assembler and write the first steps.\""), third);
    example->setTextInteractionFlags(Qt::TextSelectableByMouse);
    (new QVBoxLayout(third))->addWidget(example);
    rows->addWidget(third);

    rows->addWidget(new QLabel(tr("What it did"), this));
    log_ = new QListWidget(this);
    log_->setObjectName(QStringLiteral("assistantLog"));
    log_->setWordWrap(true);
    rows->addWidget(log_, 1);
    auto* takeBack = new QPushButton(tr("Take back its last change"), this);
    takeBack->setObjectName(QStringLiteral("assistantTakeBack"));
    rows->addWidget(takeBack, 0, Qt::AlignLeft);

    connect(toggle_, &QPushButton::clicked, this, &AssistantDialog::Toggle);
    connect(onStart_, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue(kOnStart, on); });
    connect(lookOnly_, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue(kLookOnly, on);
        connection_.SetLookOnly(on);
    });
    connect(add, &QPushButton::clicked, this, &AssistantDialog::AddToClaude);
    connect(copy, &QPushButton::clicked, this, [command] { QGuiApplication::clipboard()->setText(command->text()); });
    connect(takeBack, &QPushButton::clicked, this, &AssistantDialog::takeBackWanted);
    connect(&connection_, &AssistantConnection::stateChanged, this, &AssistantDialog::ShowState);
    connect(&connection_, &AssistantConnection::used, this, &AssistantDialog::Log);
    ShowState();
}

void AssistantDialog::ShowState() {
    const bool isOn = connection_.IsRunning();
    state_->setText(isOn ? tr("On. AI programs on this computer can use Author.") : tr("Off"));
    toggle_->setText(isOn ? tr("Turn off") : tr("Turn on"));
}

void AssistantDialog::Toggle() {
    if (connection_.IsRunning()) {
        connection_.Stop();
    } else if (const QString problem = connection_.Start(); !problem.isEmpty()) {
        state_->setText(problem);
    }
}

void AssistantDialog::AddToClaude() {
    const QString extension = Beside(QStringLiteral("SparkAssembler.mcpb"));
    if (QFileInfo::exists(extension) && QDesktopServices::openUrl(QUrl::fromLocalFile(extension))) {
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Information, tr("Add to the Claude desktop app"),
                                tr("No program opens this file. Install the Claude desktop app first. If it is installed, choose Settings, Extensions, Advanced settings, Install extension there, and "
                                   "then this file:\n\n%1").arg(extension), QMessageBox::Ok, this);
    box->setTextFormat(Qt::PlainText);
    box->setTextInteractionFlags(Qt::TextSelectableByMouse);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

void AssistantDialog::Log(const QString& tool, const QString& problem) {
    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    log_->addItem(problem.isEmpty() ? QStringLiteral("%1  %2").arg(time, tool) : tr("%1  %2 did not work: %3").arg(time, tool, problem));
    if (log_->count() > kMostLines) {
        delete log_->takeItem(0);
    }
    log_->scrollToBottom();
}

} // namespace instructor::desktop
