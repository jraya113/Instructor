#pragma once

#include "instructor/core/result.hpp"

#include <functional>
#include <string>
#include <vector>

namespace instructor::share {

/// What an operator sends to the author from the browser viewer. Everything in it comes from outside. The server has only
/// checked how long it is, and that the picture begins as a JPEG file.
struct BrowserNote {
    std::string kind;               // Such as "tool", see feedback::Kind
    std::string text;
    std::vector<std::string> about; // Names of tools, fasteners and parts
    std::string name;               // Of the operator
    std::string step;               // IDs, as in the project
    std::string station;            // Empty when the operator works at none
    std::string place;
    std::string picture;            // The bytes of a JPEG file, or empty
};

/// A note that a browser has sent before, with what became of it. It has no names of people.
struct NoteState {
    std::string id;
    std::string kind;
    std::string text;
    std::vector<std::string> about;
    std::string step;   // The ID
    std::string state;  // Such as "done", see feedback::State
    std::string answer; // Of the author. Can be empty
};

/// Who keeps the notes. The server calls both on its own threads, also on several at the same time.
struct NoteKeeper {
    /// Gives the ID of the new note, or a sentence for the operator that says what went wrong.
    std::function<core::Result<std::string>(const BrowserNote&)> take;
    /// The notes with these IDs. A browser only knows those of its own notes.
    std::function<std::vector<NoteState>(const std::vector<std::string>& ids)> find;
};

} // namespace instructor::share
