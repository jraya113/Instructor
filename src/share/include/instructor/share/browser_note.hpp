#pragma once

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

/// Keeps a note, and gives nothing, or a sentence for the operator that says what went wrong. The server calls it on its
/// own threads, also on several at the same time.
using TakeNote = std::function<std::string(const BrowserNote&)>;

} // namespace instructor::share
