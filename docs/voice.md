# Spoken commands and dictation

Both apps take spoken commands in English. The words are recognized on the computer itself, so it works without internet, and the sound is neither sent nor kept.

Turn the microphone on with **Listen** (F8) in Author, or with **Voice** in Operator. Say one command, then pause for a moment. The app shows what it heard.

## In both apps

| Say | What happens |
| --- | --- |
| "Next step", "go back", "first step", "last step", "go to step 5" | Goes to that step |
| "Play step", "stop" | Shows how the parts arrive, or ends what plays |
| "Whole model", "zoom in", "zoom out", "turn left", "turn right", "turn up", "turn down" | Changes the view |
| "What can I say" | Shows a list of examples |
| "Stop listening" | Turns the microphone off |

## In Operator

"Show instruction" or "show tools" (both are in one panel), "show drawing", "close", and "check done", which ticks the next open check. Open checks hold back "next step" in the same way as the button. While a clip plays, only "stop" counts, because the microphone hears the clip too.

## In Author

| Say | What happens |
| --- | --- |
| "Add a step", "add a step called Mount the block" | Adds a step behind the current one |
| "Set the title to Fasten the block" | Changes the title |
| "Add tool torque wrench, 25 newton meters" | Adds a tool with its setting |
| "Add a warning: The edges are sharp" | Also with "caution", "note" and "check" |
| "Write Turn in both screws by hand" | Adds a sentence to the instruction |
| "Start dictation", "stop dictation" | All that is said between them is added to the instruction |
| "Save" | Saves the project |

## How it works

1. `VoiceControl` in `apps/shared` takes sound from the microphone. Spark3D's `PhraseDetector` cuts it into phrases at the pauses.
2. whisper.cpp turns a phrase into words, on a thread of its own. `cmake/SpeechModel.cmake` fetches its model, which lies in the folder `speech` beside the apps.
3. `voice::Conversation` in `src/voice` tells commands from dictated text, and `voice::ParseSpeech` finds the command by fixed rules.
4. `MainWindow::Obey` or `VoiceInput::Obey` does it.

A command has to be the whole phrase. People talk to each other beside the device, and "who is next" must not turn the page.

The recognizer needs a processor with AVX2, which nearly all have since 2013. Without it the app says that speech recognition does not work.

## Tests

The rules and the apps are tested with words as text. On Windows, `recognizer_hears_commands` lets the system speak four commands into files, and the real recognizer has to understand them. Real microphones, accents and the noise of a shop floor need a person.
