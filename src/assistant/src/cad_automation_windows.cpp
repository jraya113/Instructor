#include "cad_automation.hpp"
#include "com_object.hpp"

#include <system_error>

namespace instructor::assistant {

namespace {

using Out = core::Result<OpenModel>;

constexpr auto kInventor = L"Inventor.Application";
constexpr auto kAlibre = L"AlibreX.AutomationHook";

std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

bool IsWritten(const std::filesystem::path& file) {
    std::error_code ec;
    return std::filesystem::file_size(file, ec) > 0 && !ec;
}

std::string NotRunning(CadProgram program) {
    return NameOf(program) + " does not run, or it was started as administrator, where other programs cannot reach it. "
                             "Ask the person to open the model there, or for a STEP file of it, for open_model.";
}

std::string Problem(CadProgram program, const ComError& error) {
    if (error.IsBusy()) {
        return NameOf(program) + " is busy. Ask the person to finish the command or to close the dialog there, and try again.";
    }
    return NameOf(program) + " did not hand over the model (" + error.what() + "). Ask the person to save it as a STEP file, for open_model.";
}

// Autodesk Inventor

/// The part or the assembly that is in front. Not an object when it is something else
ComValue InventorModel(const ComValue& inventor) {
    constexpr long kPart = 12290; // kPartDocumentObject and kAssemblyDocumentObject in its programming interface
    constexpr long kAssembly = 12291;
    auto document = inventor.Get(L"ActiveDocument");
    if (!document.IsObject()) {
        return {};
    }
    const long type = document.Get(L"DocumentType").Number();
    return type == kPart || type == kAssembly ? document : ComValue();
}

/// Writes STEP with the add-in that also does "Export > CAD Format". It keeps names and colors.
void ExportWithTranslator(const ComValue& inventor, const ComValue& document, const std::filesystem::path& file) {
    constexpr auto kStepTranslator = "{90AF7F40-0C01-11D5-8E83-0010B541CD80}";
    constexpr long kAp214 = 3; // The kind of STEP that has colors
    constexpr long kToFile = 13059; // kFileBrowseIOMechanism
    const auto translator = inventor.Get(L"ApplicationAddIns").Call(L"ItemById", {ComValue(std::string(kStepTranslator))});
    if (!translator.Get(L"Activated").IsTrue()) {
        translator.Call(L"Activate");
    }
    const auto objects = inventor.Get(L"TransientObjects");
    const auto context = objects.Call(L"CreateTranslationContext");
    context.Set(L"Type", ComValue(kToFile));
    const auto options = objects.Call(L"CreateNameValueMap");
    if (translator.Call(L"HasSaveCopyAsOptions", {document, context, options}).IsTrue()) {
        options.SetAt(L"Value", ComValue(std::string("ApplicationProtocolType")), ComValue(kAp214));
    }
    const auto target = objects.Call(L"CreateDataMedium");
    target.Set(L"FileName", ComValue(file));
    translator.Call(L"SaveCopyAs", {document, context, options, target});
}

OpenModel FromInventor(const ComValue& inventor, const std::filesystem::path& folder) {
    const auto document = InventorModel(inventor);
    OpenModel model{CadProgram::Inventor, document.Get(L"DisplayName").Text(), folder / "inventor.step"};
    try {
        ExportWithTranslator(inventor, document, model.file);
    } catch (const ComError& error) {
        if (error.IsBusy()) {
            throw;
        }
    }
    if (!IsWritten(model.file)) {
        document.Call(L"SaveAs", {ComValue(model.file), ComValue(true)}); // True saves a copy, so the document stays as it is.
    }
    return model;
}

// Alibre Design

ComValue AlibreModel(const ComValue& alibre) {
    return alibre.Get(L"Root").Get(L"TopmostSession");
}

OpenModel FromAlibre(const ComValue& alibre, const std::filesystem::path& folder) {
    const auto session = AlibreModel(alibre);
    OpenModel model{CadProgram::Alibre, session.Get(L"Name").Text(), folder / "alibre.step"};
    for (const auto* exporter : {L"ExportSTEP214", L"ExportSTEP203"}) { // The first one keeps colors.
        try {
            session.Call(exporter, {ComValue(model.file)});
        } catch (const ComError& error) {
            if (error.IsBusy()) {
                throw;
            }
        }
        if (IsWritten(model.file)) {
            return model;
        }
    }
    // Spark Assembler also reads the files of Alibre.
    const auto saved = session.Get(L"FilePath").Text();
    model.file = std::filesystem::path(std::u8string(saved.begin(), saved.end()));
    if (!IsWritten(model.file)) {
        throw ComError("it wrote no STEP file, and the model is not saved", E_FAIL);
    }
    model.remark = "Alibre wrote no STEP file, so Spark Assembler reads the saved file " + Utf8(model.file) + ". Changes that are not saved are missing.";
    return model;
}

} // namespace

std::string WhyNotAutomated(CadProgram program) {
    const ComThread thread;
    try {
        const auto running = ComValue::Running(program == CadProgram::Inventor ? kInventor : kAlibre);
        if (!running.IsObject()) {
            return NotRunning(program);
        }
        const auto model = program == CadProgram::Inventor ? InventorModel(running) : AlibreModel(running);
        return model.IsObject() ? std::string() : "No part or assembly is in front in " + NameOf(program) + ". Ask the person to open the model there.";
    } catch (const ComError& error) {
        return Problem(program, error);
    }
}

Out FetchByAutomation(CadProgram program, const std::filesystem::path& folder) {
    if (auto reason = WhyNotAutomated(program); !reason.empty()) {
        return Out::Failure(std::move(reason));
    }
    const ComThread thread;
    try {
        const bool isInventor = program == CadProgram::Inventor;
        const auto running = ComValue::Running(isInventor ? kInventor : kAlibre);
        auto model = isInventor ? FromInventor(running, folder) : FromAlibre(running, folder);
        if (!IsWritten(model.file)) {
            throw ComError("it wrote no file", E_FAIL);
        }
        return Out::Success(std::move(model));
    } catch (const ComError& error) {
        return Out::Failure(Problem(program, error));
    }
}

} // namespace instructor::assistant
