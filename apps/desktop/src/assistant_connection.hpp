#pragma once

#include "instructor/assistant/listener.hpp"
#include "instructor/assistant/mcp_server.hpp"

#include <QObject>
#include <QString>

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace instructor::desktop {

/// Lets AI programs on this computer use the tools of Author. It waits for them in threads of its own, and everything
/// that touches the window runs in the thread of this object.
class AssistantConnection final : public QObject {
    Q_OBJECT

public:
    /// `busy` says why the instruction cannot be changed right now, or gives an empty text. `file` is for the small
    /// program that AI programs start.
    AssistantConnection(std::function<std::string()> busy, std::filesystem::path file, QObject* parent);
    ~AssistantConnection() override;

    /// Before Start
    void SetTools(std::vector<assistant::Tool> tools) { tools_ = std::move(tools); }

    /// Gives what went wrong, or nothing.
    QString Start();
    void Stop();
    [[nodiscard]] bool IsRunning() const { return listener_.IsRunning(); }
    /// With this, AI programs can look at everything and change nothing.
    void SetLookOnly(bool on) { lookOnly_ = on; }

    // For tools. They run in another thread than the window.
    /// Runs this in the thread of the window and waits for it. False when the connection ends first
    bool InWindow(const std::function<void()>& action);
    /// Runs this in one more thread and waits. False when the connection ends first or `seconds` are over. The action goes on
    /// then, so it must own all that it uses.
    bool Apart(std::function<void()> action, int seconds);
    /// Waits until `isDone`. False as above
    bool WaitUntil(const std::function<bool()>& isDone, int seconds) const;

signals:
    void stateChanged();
    /// An AI program used a tool. `problem` says why it failed, and is empty otherwise.
    void used(const QString& tool, const QString& problem);

private:
    [[nodiscard]] std::string WhyNot(const assistant::Tool& tool);

    std::function<std::string()> busy_;
    std::filesystem::path file_;
    std::vector<assistant::Tool> tools_;
    std::unique_ptr<assistant::McpServer> server_;
    std::string code_;
    std::atomic<bool> lookOnly_ = false;
    std::atomic<bool> stops_ = false;
    assistant::Listener listener_; // The last one, because its threads use the others
};

} // namespace instructor::desktop
