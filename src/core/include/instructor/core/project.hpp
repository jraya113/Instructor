#pragma once

#include "instructor/core/model.hpp"

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace instructor::core {

/// Something that the operator needs for a step.
struct Tool {
    std::string name;    // "Torque wrench"
    std::string setting; // "25 Nm". Can be empty
    int count = 1;
    std::string picture{}; // The key in Project::media. Can be empty

    friend bool operator==(const Tool&, const Tool&) = default;
};

/// Screws, nuts and the like that are put in in a step.
struct Fastener {
    std::string name;   // "Socket head cap screw"
    std::string size;   // "M6 x 45". Can be empty, like the torque
    std::string torque; // "10 Nm"
    int count = 1;

    friend bool operator==(const Fastener&, const Fastener&) = default;
};

enum class NoteKind {
    Info,
    Caution, // Something can be damaged
    Warning, // Someone can be hurt
    Check,   // The operator has to check this before going on
};

struct Note {
    NoteKind kind = NoteKind::Info;
    std::string text;

    friend bool operator==(const Note&, const Note&) = default;
};

enum class MediaKind { Picture, Video, Audio, Drawing };

/// A file that belongs to a step. Its bytes are in Project::media.
struct Attachment {
    MediaKind kind = MediaKind::Picture;
    std::string media; // The key in Project::media, such as "seal.png"
    std::string caption;
    int page = 1; // Of a drawing: the one that this step is about

    friend bool operator==(const Attachment&, const Attachment&) = default;
};

/// A direction in the model, of any length
struct Direction {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    friend bool operator==(const Direction&, const Direction&) = default;
};

struct Step {
    std::string id; // Never used again in the same project, also after the step is gone
    std::string title;
    std::string text; // What to do
    std::vector<std::string> parts; // IDs of nodes that are added in this step. An assembly stands for all in it
    std::vector<Fastener> fasteners;
    std::vector<Tool> tools;
    std::vector<Note> notes;
    std::vector<Attachment> attachments;
    /// From which side a part comes to its place, by its ID in `parts`. (0, 0, 0) is for a part that does not
    /// move. The program chooses for the parts that are not here.
    std::map<std::string, Direction> arrivals{};

    friend bool operator==(const Step&, const Step&) = default;
};

/// A work instruction: a model, and the steps that put it together.
struct Project {
    std::string title;
    Model model;
    std::vector<Step> steps;
    std::map<std::string, std::string> media; // The bytes of each file, by its name
    int nextStep = 1;                         // The number in the ID of the next new step

    /// Adds an empty step before `position`, or at the end when that is too large.
    Step& AddStep(std::size_t position);
    /// Moves a step to another place. Nothing happens when one of them does not exist.
    void MoveStep(std::size_t from, std::size_t to);
    void RemoveStep(std::size_t position);

    /// Keeps the bytes of a file, and gives the name to use in Attachment::media. The name is `wanted` as far
    /// as that is free and safe. The same bytes are kept only once.
    std::string AddMedia(std::string_view wanted, std::string bytes);
    /// Drops the files that no step and no tool uses.
    void RemoveUnusedMedia();

    /// The IDs of the parts that are not there yet in the step at `position`, because a later step adds
    /// them. Parts that no step adds are there from the start.
    [[nodiscard]] std::set<std::string> PartsStillMissing(std::size_t position) const;
};

/// Steps to look at a model that has no instruction yet: one for each part or unit at the top, in the order
/// of the tree. They are only a stand-in, until someone plans the order.
[[nodiscard]] std::vector<Step> PlaceholderSteps(const Model& model);

/// True when `part` is the node `id`, or lies in it.
[[nodiscard]] bool IsInNode(std::string_view part, std::string_view id);

} // namespace instructor::core
