#pragma once

#include "instructor/core/checklist.hpp"
#include "instructor/core/flexible.hpp"
#include "instructor/core/look.hpp"
#include "instructor/core/model.hpp"

#include <cstddef>
#include <map>
#include <optional>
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
    /// Only for a check that asks for more than a tick, such as a measurement. `text` is the question, so the text
    /// and heading in here stay empty. The ID comes from RandomId.
    std::optional<Question> question{};

    friend bool operator==(const Note&, const Note&) = default;
};

/// Whether this is a check that needs an answer, such as a measured value, and not only a tick. A question stays with a note
/// while the author tries other kinds, but only a check asks it.
[[nodiscard]] bool AsksForMore(const Note& note);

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

/// Where one person works at a station, such as "Left side"
struct Place {
    std::string id; // As that of a station
    std::string name;

    friend bool operator==(const Place&, const Place&) = default;
};

/// A work station. Without places, one person does all of its steps.
struct Station {
    std::string id; // Random, so that no two stations share one, also in different projects
    std::string name;
    std::vector<Place> places;

    friend bool operator==(const Station&, const Station&) = default;
};

/// A group of steps that follow each other, such as "Build the frame". Its steps have its ID.
struct Phase {
    std::string id; // As that of a station
    std::string name;

    friend bool operator==(const Phase&, const Phase&) = default;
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
    /// The shapes that flexible parts go through in this step, first to last, by the ID of the part. A part keeps the
    /// last one until a later step changes it. See motion::ShapeChanges.
    std::map<std::string, std::vector<PartShape>> shapes{};
    std::string station{};            // The ID of the station that does the step. Empty for all of them
    std::string place{};              // The ID of the place there. Empty for all places of the station
    std::vector<std::string> after{}; // IDs of steps of other people that have to be finished first
    /// IDs of parts and assemblies that are in place, but would cover the work: not drawn in this step, or see-through.
    /// Ask SightIn from step_sight.hpp, because a part can be named here without being there yet.
    std::set<std::string> hidden{};
    std::set<std::string> seeThrough{};
    std::string phase{};              // The ID of the phase that the step is in. Empty before the first phase

    friend bool operator==(const Step&, const Step&) = default;
};

/// Which of the shop's checklists for shifts this instruction uses
struct ShiftChecklists {
    bool atStart = true;
    bool atEnd = true;

    friend bool operator==(const ShiftChecklists&, const ShiftChecklists&) = default;
};

/// A work instruction: a model, and the steps that put it together.
struct Project {
    std::string title;
    Model model;
    std::vector<Step> steps;
    std::vector<Station> stations; // Empty when the work is not divided
    /// Empty when the steps are not grouped. The steps are always in this order: first those without a phase, then those
    /// of each phase. A phase can be empty. Its functions are in phases.cpp.
    std::vector<Phase> phases;
    std::vector<Checklist> checklists; // Before and after each unit. Those for shifts belong to the shop
    ShiftChecklists shiftChecklists;
    std::map<std::string, FlexiblePart> flexible; // The parts that can bend, by their IDs
    std::map<std::string, std::string> media; // The bytes of each file, by its name
    std::map<std::string, std::string> removedMedia{}; // Files that nothing uses any more, kept for History. Not saved
    Look look{};                              // Colors and font, wherever the instruction is shown
    int nextStep = 1;                         // The number in the ID of the next new step

    /// Adds an empty step before `position`, or at the end when that is too large. It joins the phase of the step before it.
    Step& AddStep(std::size_t position);
    /// Moves a step to another place. Nothing happens when one of them does not exist. In another phase, it joins that one.
    void MoveStep(std::size_t from, std::size_t to);
    /// The same, for a place between two phases: says which of them it joins. Empty for the steps before the first phase.
    /// Gives where the step is then, because it always stays among the steps of its phase.
    std::size_t MoveStep(std::size_t from, std::size_t to, const std::string& phase);
    void RemoveStep(std::size_t position);

    /// Takes over the stations, and gives the steps and checklists of those that are gone back to everyone.
    void SetStations(std::vector<Station> wanted);
    /// The positions of the steps that someone at this place does, in order. Steps for everyone are among them.
    /// An empty station gives all steps, and an empty place those of the whole station.
    [[nodiscard]] std::vector<std::size_t> StepsAt(std::string_view station, std::string_view place) const;
    /// The positions of the steps that have to be finished before this one, and that `after` names.
    [[nodiscard]] std::vector<std::size_t> StepsBefore(std::size_t position) const;
    /// Whether different people may do these two steps at the same time: nobody does both, and neither has to wait for
    /// the other, also not through steps between them.
    [[nodiscard]] bool MayRunTogether(std::size_t one, std::size_t other) const;
    /// Such as "Station 1, Left side". Empty for a step for everyone.
    [[nodiscard]] std::string WhereOf(const Step& step) const;

    /// Begins a phase with this step. It takes over the steps from there to the end of the phase that they were in. Behind
    /// the last step, it is an empty phase at the end. Gives the ID.
    std::string StartPhase(std::size_t position, std::string name);
    /// Takes over the names and the order of the phases. The steps move with them. Those of a phase that is gone join the
    /// one that was before it.
    void SetPhases(std::vector<Phase> wanted);
    /// Null for a step without a phase
    [[nodiscard]] const Phase* PhaseOf(const Step& step) const;
    /// The name of the phase that begins with the step at `position`, for a list that has only the steps at `own`. Empty
    /// when it goes on or when there is none.
    [[nodiscard]] std::string PhaseStartingAt(const std::vector<std::size_t>& own, std::size_t position) const;
    /// Puts the steps into the order of the phases, and forgets phases that do not exist.
    void OrderByPhases();

    /// Keeps the bytes of a file, and gives the name to use in Attachment::media. The name is `wanted` as far
    /// as that is free and safe. The same bytes are kept only once. No other file ever gets the name of a removed one.
    std::string AddMedia(std::string_view wanted, std::string bytes);
    /// Moves the files that no step and no tool uses to `removedMedia`.
    void RemoveUnusedMedia();

    /// The IDs of the parts that are not there yet in the step at `position`, because a later step adds
    /// them. Parts that no step adds are there from the start, and so are fixtures.
    [[nodiscard]] std::set<std::string> PartsStillMissing(std::size_t position) const;

    /// History finds changes with it, so every new field belongs in it.
    friend bool operator==(const Project&, const Project&) = default;
};

/// The names of the files that these steps and their tools use
[[nodiscard]] std::set<std::string> MediaOf(const std::vector<Step>& steps);

/// Steps to look at a model that has no instruction yet: one for each part or unit at the top, in the order
/// of the tree, without the fixtures. They are only a stand-in, until someone plans the order.
[[nodiscard]] std::vector<Step> PlaceholderSteps(const Model& model);

/// A new ID for a station or a place
[[nodiscard]] std::string RandomId();

/// True when `part` is the node `id`, or lies in it.
[[nodiscard]] bool IsInNode(std::string_view part, std::string_view id);

} // namespace instructor::core
