#include "cad_automation.hpp"

namespace instructor::assistant {

std::string WhyNotAutomated(CadProgram program) {
    return NameOf(program) + " only runs on Windows. Ask the person for a file of the model, for open_model.";
}

core::Result<OpenModel> FetchByAutomation(CadProgram program, const std::filesystem::path&) {
    return core::Result<OpenModel>::Failure(WhyNotAutomated(program));
}

} // namespace instructor::assistant
