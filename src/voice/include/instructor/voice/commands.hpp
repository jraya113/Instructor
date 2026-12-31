#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace instructor::voice {

enum class Action {
    None, // Not a command. Nothing may happen then
    // In both apps
    NextStep,
    PreviousStep,
    FirstStep,
    LastStep,
    GoToStep,  // `number`, counted from 1
    PlayStep,  // How the parts arrive
    Stop,      // What plays now
    WholeModel,
    ZoomIn,
    ZoomOut,
    TurnLeft,
    TurnRight,
    TurnUp,
    TurnDown,
    Help,
    StopListening,
    // For the operator
    ShowTools,
    ShowInstruction,
    ShowDrawing,
    ClosePanel,
    CheckDone, // Ticks the next open check
    // For the author
    AddStep,   // `text` is its title, or empty
    SetTitle,  // `text`
    AddTool,   // `text` is its name, and `setting` can be empty
    AddInfo,   // `text`, like the next three
    AddCaution,
    AddWarning,
    AddCheck,
    Write,     // Adds `text` to the instruction
    StartDictation, // All that follows is text, until StopDictation
    StopDictation,
    Save,
};

struct Command {
    Action action = Action::None;
    std::string text{};
    std::string setting{}; // "25 Nm"
    int number = 0;

    friend bool operator==(const Command&, const Command&) = default;
};

/// Turns one spoken phrase into a command, by fixed rules, so that the same words always do the same.
///
/// A command has to be the whole phrase. "Next" goes on, but "who is next" does not, because people also talk
/// to each other beside the device. Only commands that take a text, such as "add a warning", have words after them.
[[nodiscard]] Command ParseSpeech(std::string_view phrase);

enum class App { Author, Operator };

/// What can be said in this app, with an example for each command
[[nodiscard]] std::vector<std::string> Examples(App app);

/// Prepares the speech recognizer for the words of this app
[[nodiscard]] std::string Hint(App app);

} // namespace instructor::voice
