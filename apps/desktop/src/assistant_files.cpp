#include "assistant_files.hpp"

#include "assistant_connection.hpp"
#include "main_window.hpp"

#include "instructor/assistant/cad_programs.hpp"
#include "instructor/assistant/schema.hpp"
#include "instructor/cad/open_model.hpp"

#include <QFileInfo>
#include <QTemporaryDir>

#include <algorithm>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace instructor::desktop {

namespace {

using assistant::CadProgram;
using assistant::ObjectWith;
using assistant::OneOf;
using assistant::Property;
using assistant::Tool;
using assistant::ToolAnswer;
using nlohmann::json;

constexpr int kLongestFetch = 300;  // Seconds
constexpr int kLongestOpening = 150;
constexpr auto kEnded = "Author has ended the connection.";

ToolAnswer Failed(std::string why) {
    return {false, std::move(why)};
}

ToolAnswer FailedWith(const QString& why) {
    return {false, why.toStdString()};
}

/// Files on other computers would let a text that the AI program has read somewhere send the user's sign-in there.
/// Mapped drives still work.
bool IsOnNetwork(const QString& path) {
    return path.startsWith(QStringLiteral("//")) || path.startsWith(QStringLiteral("\\\\"));
}

/// Why this cannot be opened, or an empty text
std::string WhyNotToOpen(const QString& path) {
    const QFileInfo file(path);
    if (!file.isAbsolute() || IsOnNetwork(path)) {
        return "Give the full path of a file on a drive of this computer.";
    }
    const auto endings = cad::ModelEndings();
    const auto ending = QLatin1Char('.') + file.suffix().toLower();
    if (!cad::IsProjectFile(path.toStdU16String()) && std::ranges::find(endings, ending.toStdString()) == endings.end()) {
        std::string known(core::kProjectEnding);
        for (const auto& each : endings) {
            known += ' ' + each;
        }
        return "Spark Assembler does not read files with this ending. It reads:" + (' ' + known);
    }
    return file.isFile() ? std::string() : "There is no such file.";
}

/// Opens it in the window and waits. `more` goes into the answer. `isCopy` as in MainWindow::OpenFile.
ToolAnswer Open(MainWindow& window, AssistantConnection& connection, const QString& path, json more, bool isCopy = false) {
    struct Opening {
        std::mutex mutex;
        std::optional<QString> problem; // Empty when it is open
    };
    const auto opening = std::make_shared<Opening>();
    QString refused;
    const bool ran = connection.InWindow([&] {
        if (window.isWindowModified()) {
            refused = QStringLiteral("The instruction that is open in Author has changes that are not saved. Ask the person to save it, or whether you may do that with save_instruction.");
            return;
        }
        window.OpenFile(path, [opening](const QString& problem) {
            const std::lock_guard lock(opening->mutex);
            opening->problem = problem;
        }, isCopy);
    });
    if (!ran) {
        return Failed(kEnded);
    }
    if (!refused.isEmpty()) {
        return FailedWith(refused);
    }
    const auto isOver = [opening] {
        const std::lock_guard lock(opening->mutex);
        return opening->problem.has_value();
    };
    if (!connection.WaitUntil(isOver, kLongestOpening)) {
        return Failed("The model is large, and Author is still opening it. Call get_instruction in a minute.");
    }
    if (!opening->problem->isEmpty()) {
        return FailedWith(*opening->problem);
    }
    const bool told = connection.InWindow([&] {
        const auto& project = window.Project();
        more["opened"] = project.title;
        more["parts"] = core::PartsOf(project.model).size();
        more["steps"] = project.steps.size();
        if (!project.model.warnings.empty()) {
            more["warnings"] = project.model.warnings; // The person sees them too.
        }
    });
    return told ? ToolAnswer{true, more.dump(-1, ' ', false, json::error_handler_t::replace)} : Failed(kEnded);
}

ToolAnswer Fetch(MainWindow& window, AssistantConnection& connection, const std::string& wanted) {
    struct Fetching {
        QTemporaryDir folder; // Goes with the last one who uses it
        core::Result<assistant::OpenModel> model;
    };
    const auto fetching = std::make_shared<Fetching>();
    if (!fetching->folder.isValid()) {
        return Failed("Author cannot make a folder for the model. The disk may be full.");
    }
    const bool isThere = connection.Apart(
        [fetching, wanted] {
            const std::filesystem::path folder(fetching->folder.path().toStdU16String());
            fetching->model = wanted == "spark3d"    ? assistant::FetchFrom(CadProgram::Spark3D, folder)
                              : wanted == "alibre"   ? assistant::FetchFrom(CadProgram::Alibre, folder)
                              : wanted == "inventor" ? assistant::FetchFrom(CadProgram::Inventor, folder)
                                                     : assistant::FetchFromAny(folder);
        },
        kLongestFetch);
    if (!isThere) {
        return Failed("The CAD program did not hand over the model in time. Ask the person whether it shows a message, or for a STEP file of the model.");
    }
    if (!fetching->model) {
        return Failed(fetching->model.error);
    }
    const auto& model = fetching->model.value;
    json more{{"from", assistant::NameOf(model.program)}};
    if (!model.remark.empty()) {
        more["remark"] = model.remark;
    }
    const std::filesystem::path folder(fetching->folder.path().toStdU16String());
    const bool isCopy = model.file.parent_path() == folder; // Otherwise it is the file that the CAD program has open.
    return Open(window, connection, QString::fromStdU16String(model.file.u16string()), std::move(more), isCopy);
}

/// In the thread of the window
ToolAnswer Save(MainWindow& window, const QString& wanted, bool mayReplace) {
    if (window.Project().model.roots.empty()) {
        return Failed("Nothing is open in Author.");
    }
    const QString path = wanted.isEmpty() ? window.File() : wanted;
    if (path.isEmpty()) {
        return Failed("This instruction has no file yet. Ask the person where to save it, and give the full path with the ending .winst.");
    }
    const QFileInfo file(path);
    const bool isOwn = !window.File().isEmpty() && file == QFileInfo(window.File());
    if (!isOwn && (!file.isAbsolute() || IsOnNetwork(path) || !cad::IsProjectFile(path.toStdU16String()))) {
        return Failed("Give a full path on a drive of this computer, with the ending .winst.");
    }
    if (isOwn && window.HasChangedOnDisk()) {
        return Failed("Someone else has changed the file since it was opened. Ask the person to save it in Author, where they can choose what to do.");
    }
    if (!isOwn && file.exists() && !mayReplace) {
        return Failed("This file exists already. Ask the person whether to replace it, and only then set \"replace\".");
    }
    if (const auto problem = window.SaveTo(path); !problem.isEmpty()) {
        return FailedWith(problem);
    }
    return {true, "Saved as " + path.toStdString()};
}

} // namespace

std::vector<Tool> MakeAssistantFileTools(MainWindow& window, AssistantConnection& connection) {
    std::vector<Tool> tools;
    tools.push_back({"get_model_from_cad",
                     "Takes the part or the assembly that is in front in Spark3D, Alibre Design or Autodesk Inventor, and starts a new instruction from it in Author. "
                     "The CAD program must be running on this computer. Nothing changes in it. For all other CAD programs, ask the person for a STEP file and use open_model.",
                     ObjectWith({{"program", OneOf({"spark3d", "alibre", "inventor"}, "Which one. Not needed when only one of them has a model open")}}), true,
                     [&](const json& arguments) { return Fetch(window, connection, arguments.value("program", std::string())); }});
    tools.push_back({"open_model",
                     "Opens a file in Author: an instruction (.winst), or a model, which starts a new instruction. It reads STEP, IGES, SPARK, Alibre, Inventor and mesh files.",
                     ObjectWith({{"file", Property("string", "The full path")}}, {"file"}), true, [&](const json& arguments) {
                         const auto path = QString::fromStdString(arguments["file"].get<std::string>());
                         auto why = WhyNotToOpen(path);
                         return why.empty() ? Open(window, connection, path, json::object()) : Failed(std::move(why));
                     }});
    tools.push_back({"save_instruction", "Saves the instruction that is open in Author. Do it when the person wants it saved.",
                     ObjectWith({{"file", Property("string", "The full path, with the ending .winst. Without it, the file that is open")},
                                 {"replace", Property("boolean", "Replaces another file. Only when the person said so")}}),
                     true, [&](const json& arguments) {
                         ToolAnswer answer;
                         const bool ran = connection.InWindow(
                             [&] { answer = Save(window, QString::fromStdString(arguments.value("file", std::string())), arguments.value("replace", false)); });
                         return ran ? answer : Failed(kEnded);
                     }});
    return tools;
}

} // namespace instructor::desktop
