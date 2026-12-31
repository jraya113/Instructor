#pragma once

#include "instructor/assistant/mcp_server.hpp"

#include <vector>

namespace instructor::desktop {

class AssistantConnection;
class MainWindow;

/// The tools that open models and save instructions. Both must live as long as the tools.
[[nodiscard]] std::vector<assistant::Tool> MakeAssistantFileTools(MainWindow& window, AssistantConnection& connection);

} // namespace instructor::desktop
