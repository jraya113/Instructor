#include "assistant_connection.hpp"

#include "instructor/assistant/connection_file.hpp"

#include <QMetaObject>
#include <QRandomGenerator>

#include <chrono>
#include <exception>
#include <mutex>
#include <thread>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr std::chrono::milliseconds kLook(50); // Between two looks at whether something has ended

/// Nobody can guess it, so a program that sends it has read our file.
std::string NewCode() {
    std::string code;
    for (int i = 0; i < 4; ++i) {
        code += QString::number(QRandomGenerator::system()->generate64(), 16).rightJustified(16, QLatin1Char('0')).toStdString();
    }
    return code;
}

} // namespace

AssistantConnection::AssistantConnection(std::function<std::string()> busy, std::filesystem::path file, QObject* parent)
    : QObject(parent), busy_(std::move(busy)), file_(std::move(file)) {}

AssistantConnection::~AssistantConnection() {
    blockSignals(true);
    Stop();
}

QString AssistantConnection::Start() {
    Stop();
    server_ = std::make_unique<assistant::McpServer>();
    for (const auto& tool : tools_) {
        server_->AddTool(tool);
    }
    server_->SetGate([this](const assistant::Tool& tool) { return WhyNot(tool); });
    server_->SetLog([this](const std::string& tool, const std::string& problem) { emit used(QString::fromStdString(tool), QString::fromStdString(problem)); });
    code_ = NewCode();
    stops_ = false;
    const int port = listener_.Start(code_, [this](const std::string& message) { return server_->Answer(message); });
    if (port == 0) {
        return tr("This computer does not let Author wait for other programs.");
    }
    if (!assistant::WriteConnection(file_, {port, code_, server_->FirstReplies()})) {
        Stop();
        return tr("The file %1 cannot be written.").arg(QString::fromStdU16String(file_.u16string()));
    }
    emit stateChanged();
    return {};
}

void AssistantConnection::Stop() {
    if (!IsRunning()) {
        return;
    }
    stops_ = true;
    listener_.Stop();
    // Another Author can have turned its connection on since. The file is for that one then.
    if (auto known = assistant::ReadConnection(file_); known.code == code_) {
        known.port = 0;
        known.code.clear();
        assistant::WriteConnection(file_, known);
    }
    emit stateChanged();
}

std::string AssistantConnection::WhyNot(const assistant::Tool& tool) {
    if (!tool.changes) {
        return {};
    }
    if (lookOnly_) {
        return "The person only lets you look. Tell them to clear \"Only look, change nothing\" in Author's window \"Connect an AI program\" if you should change something.";
    }
    std::string reason;
    return InWindow([&] { reason = busy_(); }) ? reason : "Author has ended the connection.";
}

bool AssistantConnection::InWindow(const std::function<void()>& action) {
    struct Visit {
        std::mutex mutex;
        bool isOver = false; // Done, or nobody waits for it any more
        std::exception_ptr problem;
    };
    const auto visit = std::make_shared<Visit>();
    QMetaObject::invokeMethod(
        this,
        [visit, &action] {
            const std::lock_guard lock(visit->mutex);
            if (visit->isOver) {
                return; // `action` is gone.
            }
            try {
                action();
            } catch (...) {
                visit->problem = std::current_exception();
            }
            visit->isOver = true;
        },
        Qt::QueuedConnection);
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        std::unique_lock lock(visit->mutex, std::try_to_lock);
        if (!lock) {
            continue;
        }
        if (visit->isOver) {
            break;
        }
        if (stops_) {
            visit->isOver = true;
            return false;
        }
    }
    if (visit->problem) {
        std::rethrow_exception(visit->problem);
    }
    return true;
}

bool AssistantConnection::WaitUntil(const std::function<bool()>& isDone, int seconds) const {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (!isDone()) {
        if (stops_ || std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(kLook);
    }
    return true;
}

bool AssistantConnection::Apart(std::function<void()> action, int seconds) {
    const auto isDone = std::make_shared<std::atomic<bool>>(false);
    std::thread([isDone, action = std::move(action)] {
        action();
        *isDone = true;
    }).detach();
    return WaitUntil([isDone] { return isDone->load(); }, seconds);
}

} // namespace instructor::desktop
