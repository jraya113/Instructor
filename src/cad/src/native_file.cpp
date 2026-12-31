#include "native_file.hpp"

#include "spark3d/process/process_runner.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#endif

namespace instructor::cad {

namespace {

namespace process = spark3d::process;

constexpr auto kLongest = std::chrono::minutes(2); // Usual files take a second.
constexpr const char* kInventorAssembly = ".iam";

std::string Ending(const std::filesystem::path& path) {
    std::string ending = process::PathToUtf8(path.extension());
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ending;
}

/// The folder of the running program. cadmpeg is only started from there, never from the search path.
std::filesystem::path ProgramFolder() {
#ifdef _WIN32
    std::wstring name(32768, L'\0'); // The longest path of Windows
    name.resize(GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size())));
    return std::filesystem::path(name).parent_path();
#else
    std::error_code failed;
    return std::filesystem::read_symlink("/proc/self/exe", failed).parent_path();
#endif
}

/// "asm_box" from "component asm_box is not available: ..."
std::string PartOf(const std::string& message) {
    constexpr std::string_view kBefore = "component ";
    const auto end = message.find(" is not available");
    return message.starts_with(kBefore) && end != std::string::npos ? message.substr(kBefore.size(), end - kBefore.size()) : std::string();
}

/// The parts that were not found, from cadmpeg's report
std::vector<std::string> MissingParts(const std::string& report) {
    const auto json = nlohmann::json::parse(report, nullptr, false);
    const auto losses = json.is_discarded() ? nlohmann::json() : json.value("/decode_report/losses"_json_pointer, nlohmann::json());
    std::vector<std::string> names;
    for (const auto& loss : losses) {
        if (loss.value("/code/value/kind"_json_pointer, "") != "assembly_components_external") {
            continue;
        }
        std::string name = PartOf(loss.value("message", ""));
        if (name.empty()) {
            name = "a part without a name";
        }
        if (std::find(names.begin(), names.end(), name) == names.end()) {
            names.push_back(std::move(name));
        }
    }
    return names;
}

} // namespace

const std::vector<std::string>& NativeEndings() {
    static const std::vector<std::string> kEndings{".ad_prt", ".ad_asm", ".ipt"};
    return kEndings;
}

bool IsNativeFile(const std::filesystem::path& path) {
    const std::string ending = Ending(path);
    return ending == kInventorAssembly || std::find(NativeEndings().begin(), NativeEndings().end(), ending) != NativeEndings().end();
}

std::string MissingPartsText(const std::vector<std::string>& names) {
    std::string list;
    for (const auto& name : names) {
        list += (list.empty() ? "" : ", ") + name;
    }
    return "The files of these parts were not found: " + list + ". Put them into the folder of the assembly.";
}

core::Result<ConvertedFile> ConvertToStep(const std::filesystem::path& path, const std::filesystem::path& folder) {
    using Out = core::Result<ConvertedFile>;
    const std::string file = process::PathToUtf8(path.filename());
    if (Ending(path) == kInventorAssembly) {
        return Out::Failure("Assemblies of Inventor cannot be opened directly. Save " + file + " as STEP in Inventor, and open the STEP file.");
    }
#ifdef _WIN32
    const auto program = ProgramFolder() / "cadmpeg.exe";
#else
    const auto program = ProgramFolder() / "cadmpeg";
#endif
    std::error_code failed;
    if (!std::filesystem::is_regular_file(program, failed)) {
        return Out::Failure("The program cadmpeg, which reads files of Alibre and Inventor, is missing beside the app. Save " + file +
                            " as STEP, and open the STEP file.");
    }

    constexpr const char* kStep = "model.step";
    constexpr const char* kReport = "report.json";
    // It reads the original, because it looks for the parts of an assembly beside it.
    const auto source = std::filesystem::absolute(path, failed);
    const int code = process::RunProcess({process::PathToUtf8(program), "convert", "--force", process::PathToUtf8(source), "-o", kStep, "--report", kReport},
                                         {kLongest, folder});
    if (code == process::kTimedOut) {
        return Out::Failure("Reading " + file + " took too long, so it may be damaged.");
    }
    ConvertedFile converted;
    converted.step = folder / kStep;
    if (code != 0 || !std::filesystem::is_regular_file(converted.step, failed)) {
        return Out::Failure("The file " + file + " cannot be read. Save it as STEP in the program that made it, and open the STEP file.");
    }
    // It also succeeds when parts are missing, so only the report tells.
    std::ifstream report(folder / kReport, std::ios::binary);
    converted.missingParts = MissingParts({std::istreambuf_iterator<char>(report), {}});
    return Out::Success(std::move(converted));
}

} // namespace instructor::cad
