#include "instructor/assistant/cad_programs.hpp"

#include "cad_automation.hpp"
#include "instructor/assistant/connection_file.hpp"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <vector>
#include <fstream>
#include <iterator>
#include <optional>

namespace instructor::assistant {

namespace {

using nlohmann::json;
using Out = core::Result<OpenModel>;

constexpr std::array kPrograms{CadProgram::Spark3D, CadProgram::Alibre, CadProgram::Inventor};
constexpr time_t kConnectSeconds = 2;
constexpr time_t kAnswerSeconds = 60;

std::filesystem::path FromUtf8(const std::string& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}


/// Asks Spark3D which documents are open. Nothing when it does not answer
std::optional<std::string> AskSpark3D() {
    constexpr int kUsualPort = 8765;
    int port = kUsualPort;
    std::ifstream in(UserDataFolder() / "SPARK3D" / "assistant.json", std::ios::binary); // There while its AI connection is on
    const auto file = json::parse(std::string(std::istreambuf_iterator<char>(in), {}), nullptr, false);
    if (file.is_object() && file.contains("port") && file["port"].is_number_integer()) {
        port = file["port"].get<int>();
    }
    constexpr int kLastPort = 65535;
    if (port <= 0 || port > kLastPort) {
        return std::nullopt;
    }
    httplib::Client spark("127.0.0.1", port);
    spark.set_connection_timeout(kConnectSeconds);
    spark.set_read_timeout(kAnswerSeconds);
    const json call{{"jsonrpc", "2.0"}, {"id", 1}, {"method", "tools/call"}, {"params", {{"name", "list_documents"}, {"arguments", json::object()}}}};
    const auto answer = spark.Post("/mcp", call.dump(), "application/json");
    if (!answer || answer->status != httplib::StatusCode::OK_200) {
        return std::nullopt;
    }
    const auto reply = json::parse(answer->body, nullptr, false);
    const json::json_pointer kText("/result/content/0/text");
    if (reply.is_discarded() || !reply.contains(kText) || !reply[kText].is_string()) {
        return std::nullopt;
    }
    return reply[kText].get<std::string>();
}

} // namespace

std::string NameOf(CadProgram program) {
    switch (program) {
    case CadProgram::Spark3D:
        return "Spark3D";
    case CadProgram::Alibre:
        return "Alibre Design";
    case CadProgram::Inventor:
        return "Autodesk Inventor";
    }
    return {};
}

Out ShownInSpark3D(const std::string& answer) {
    const auto reply = json::parse(answer, nullptr, false);
    if (!reply.is_object() || !reply.contains("documents") || !reply["documents"].is_array()) {
        return Out::Failure("Spark3D gave an answer that Spark Assembler does not understand. Open the saved file with open_model instead.");
    }
    const json* shown = nullptr;
    int models = 0;
    const auto textOf = [](const json& document, const char* field) {
        const auto found = document.find(field);
        return found != document.end() && found->is_string() ? found->get<std::string>() : std::string();
    };
    for (const auto& document : reply["documents"]) {
        if (!document.is_object()) {
            continue;
        }
        const auto kind = textOf(document, "kind");
        if (kind != "assembly" && kind != "part") {
            continue; // Such as a drawing
        }
        ++models;
        if (!shown || document.value("shown", json()) == true) { // The only model is meant, also behind a drawing.
            shown = &document;
        }
    }
    if (!shown || (models > 1 && shown->value("shown", json()) != true)) {
        return Out::Failure(models == 0 ? "No part or assembly is open in Spark3D. Ask the person to open the model there."
                                        : "Several models are open in Spark3D. Ask the person to click on the one that is meant, and try again.");
    }
    const auto name = textOf(*shown, "name");
    const auto file = textOf(*shown, "file");
    if (file.empty()) {
        return Out::Failure("\"" + name + "\" has never been saved in Spark3D. Ask the person to save it there, and try again.");
    }
    if (shown->value("unsaved_changes", json()) == true) {
        return Out::Failure("\"" + name + "\" has changes that are not saved in Spark3D. Ask the person to save it there, and try again. Without them, open " + file + " with open_model.");
    }
    return Out::Success({CadProgram::Spark3D, name, FromUtf8(file)});
}

Out FetchFrom(CadProgram program, const std::filesystem::path& folder) {
    if (program != CadProgram::Spark3D) {
        return FetchByAutomation(program, folder);
    }
    const auto answer = AskSpark3D();
    return answer ? ShownInSpark3D(*answer) : Out::Failure(WhyNotReady(program));
}

std::string WhyNotReady(CadProgram program) {
    if (program != CadProgram::Spark3D) {
        return WhyNotAutomated(program);
    }
    if (const auto answer = AskSpark3D()) {
        const auto shown = ShownInSpark3D(*answer);
        return shown.ok ? std::string() : shown.error;
    }
    return "Spark3D does not answer. Ask the person to open it and to turn on its AI connection there (Manage > AI Assistant), or to say where the saved file is, for open_model.";
}

Out FetchFromAny(const std::filesystem::path& folder) {
    std::vector<CadProgram> ready;
    std::string reasons;
    for (const auto program : kPrograms) {
        const auto reason = WhyNotReady(program);
        if (reason.empty()) {
            ready.push_back(program);
        } else {
            reasons += "\n" + NameOf(program) + ": " + reason;
        }
    }
    if (ready.size() == 1) {
        return FetchFrom(ready.front(), folder);
    }
    if (ready.empty()) {
        return Out::Failure("No CAD program has a model that Spark Assembler can get." + reasons);
    }
    std::string names;
    for (const auto program : ready) {
        names += (names.empty() ? "" : ", ") + NameOf(program);
    }
    return Out::Failure("Models are open in several programs: " + names + ". Ask the person which one is meant, and name it in \"program\".");
}

} // namespace instructor::assistant
