#pragma once

#include "instructor/assistant/mcp_server.hpp"

#include <vector>

namespace instructor::desktop {

class AssistantConnection;
class MainWindow;

/// What AI programs can do in this window. Both must live as long as the tools.
[[nodiscard]] std::vector<assistant::Tool> MakeAssistantTools(MainWindow& window, AssistantConnection& connection);

} // namespace instructor::desktop
