#include "instructor/feedback/feedback.hpp"

#include "instructor/checklists/files.hpp"
#include "spark3d/package/safe_file.hpp"

#include <algorithm>
#include <exception>
#include <map>
#include <optional>
#include <system_error>
#include <utility>

namespace instructor::feedback {

namespace {

namespace fs = std::filesystem;
using checklists::ReadFile;

// The folders in the one for feedback
constexpr const char* kNotes = "notes";
constexpr const char* kPictures = "pictures";
constexpr const char* kAnswers = "answers";

/// The .json files in a folder, in the order of their names, which begin with the time. A folder that is not there is empty.
std::vector<fs::path> FilesIn(const fs::path& folder, std::error_code& problem) {
    std::vector<fs::path> files;
    if (!fs::exists(folder, problem)) {
        return files;
    }
    for (fs::directory_iterator it(folder, problem), end; !problem && it != end; it.increment(problem)) {
        if (it->path().extension() == ".json") {
            files.push_back(it->path());
        }
    }
    std::ranges::sort(files);
    return files;
}

/// Writes a new file. One that is there already with the same bytes is fine, because it can come from a delivery that
/// was interrupted.
core::Result<bool> WriteNew(const fs::path& file, std::string_view bytes, const std::string& what) {
    using Out = core::Result<bool>;
    std::error_code problem;
    fs::create_directories(file.parent_path(), problem);
    if (problem) {
        return Out::Failure(what + " cannot be saved. " + problem.message());
    }
    if (fs::exists(file, problem)) {
        return ReadFile(file) == bytes ? Out::Success(true) : Out::Failure(what + " is there already, and is never changed.");
    }
    if (const auto failure = spark3d::package::WriteSafely(file, bytes); !failure.empty()) {
        return Out::Failure(what + " cannot be saved. " + failure);
    }
    return ReadFile(file) == bytes ? Out::Success(true) : Out::Failure(what + " did not arrive whole.");
}

/// Reads all files of a folder with `parse`, and says which ones cannot be read.
template <typename Entry>
std::vector<Entry> ReadAll(const fs::path& folder, core::Result<Entry> (*parse)(std::string_view), std::vector<std::string>& problems) {
    std::vector<Entry> all;
    std::error_code problem;
    for (const auto& file : FilesIn(folder, problem)) {
        const auto bytes = ReadFile(file);
        auto entry = bytes ? parse(*bytes) : core::Result<Entry>::Failure("The file cannot be read.");
        if (entry) {
            all.push_back(std::move(entry.value));
        } else {
            problems.push_back(checklists::NameOf(file) + ": " + entry.error);
        }
    }
    if (problem) {
        problems.push_back("The feedback cannot be read. " + problem.message());
    }
    return all;
}

} // namespace

fs::path FeedbackIn(const fs::path& folder) { return folder / "feedback"; }

fs::path PictureOf(const Note& note, const fs::path& feedback) {
    return note.hasPicture && checklists::IsSafeId(note.id) ? feedback / kPictures / (note.id + ".jpg") : fs::path();
}

core::Result<bool> SaveNote(Note note, std::string_view picture, const fs::path& feedback) {
    using Out = core::Result<bool>;
    if (!checklists::IsSafeId(note.id)) {
        return Out::Failure("The note cannot be saved, because its ID is damaged.");
    }
    note.hasPicture = !picture.empty();
    if (note.hasPicture) { // First, so that whoever finds the note finds its picture too.
        if (const auto saved = WriteNew(PictureOf(note, feedback), picture, "The picture of the note"); !saved) {
            return saved;
        }
    }
    try {
        return WriteNew(feedback / kNotes / (note.id + ".json"), ToJson(note), "The note");
    } catch (const std::exception& problem) { // Text that is not UTF-8
        return Out::Failure(std::string("The note cannot be saved. ") + problem.what());
    }
}

core::Result<bool> SaveAnswer(const Answer& answer, const fs::path& feedback) {
    using Out = core::Result<bool>;
    if (!checklists::IsSafeId(answer.id) || !checklists::IsSafeId(answer.note)) {
        return Out::Failure("The answer cannot be saved, because its ID is damaged.");
    }
    try {
        return WriteNew(feedback / kAnswers / (answer.id + ".json"), ToJson(answer), "The answer");
    } catch (const std::exception& problem) {
        return Out::Failure(std::string("The answer cannot be saved. ") + problem.what());
    }
}

Found ReadFeedback(const fs::path& feedback) {
    Found found;
    std::map<std::string, std::vector<Answer>> answers; // By the ID of the note
    for (auto& answer : ReadAll<Answer>(feedback / kAnswers, AnswerFromJson, found.problems)) {
        answers[answer.note].push_back(std::move(answer));
    }
    for (auto& note : ReadAll<Note>(feedback / kNotes, NoteFromJson, found.problems)) {
        auto& own = answers[note.id];
        std::ranges::stable_sort(own, {}, [](const auto& answer) { return answer.written.utc; });
        found.messages.push_back({std::move(note), std::move(own)});
    }
    std::ranges::stable_sort(found.messages, std::ranges::greater(), [](const auto& message) { return message.note.written.utc; });
    return found;
}

core::Result<int> DeliverNotes(const fs::path& device, const fs::path& shop) {
    using Out = core::Result<int>;
    int count = 0;
    std::error_code problem;
    for (const auto& file : FilesIn(device / kNotes, problem)) {
        const auto json = ReadFile(file);
        const auto note = json ? NoteFromJson(*json) : core::Result<Note>::Failure("The file cannot be read.");
        if (!note) {
            return Out::Failure("The note " + checklists::NameOf(file) + " on this device cannot be sent. " + note.error);
        }
        const auto picture = PictureOf(note.value, device);
        const auto bytes = picture.empty() ? std::optional(std::string()) : ReadFile(picture);
        if (!bytes) {
            return Out::Failure("The picture of a note on this device cannot be read, so the note is not sent.");
        }
        if (const auto saved = SaveNote(note.value, *bytes, shop); !saved) {
            return Out::Failure(saved.error);
        }
        fs::remove(file, problem); // Before the picture, so that no note is ever without its picture.
        if (!problem && !picture.empty()) {
            fs::remove(picture, problem);
        }
        if (problem) {
            break;
        }
        ++count;
    }
    return problem ? Out::Failure("The notes on this device cannot be sent. " + problem.message()) : Out::Success(count);
}

} // namespace instructor::feedback
