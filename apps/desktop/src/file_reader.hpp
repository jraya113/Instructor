#pragma once

#include "instructor/core/model_link.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/project_file.hpp"
#include "instructor/core/result.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace instructor::desktop {

/// Reads a project or a model in the background, one at a time.
class FileReader final : public QObject {
    Q_OBJECT

public:
    struct Wanted {
        QString path;
        /// Gets what went wrong, or nothing. Without it, the author is told, and can be asked.
        std::function<void(const QString& problem)> tell{};
        bool isCopy = false; ///< A model in a temporary file, which the instruction should not be linked to
        std::optional<std::string> document{}; ///< The name of one of the models in a file with several
    };
    struct Found {
        Wanted wanted{};
        std::optional<core::FileState> state{}; ///< Of the file, before the reading, so that a change during it counts
        /// The models in the file, when the author has to choose one. Then nothing was read.
        std::vector<core::ModelInFile> choices{};
        core::Result<core::Project> result = core::Result<core::Project>::Failure({});
    };

    explicit FileReader(QObject* parent);
    ~FileReader() override;

    [[nodiscard]] bool IsReading() const { return reading_.isRunning(); }
    /// Begins. Not while IsReading
    void Read(Wanted wanted);

signals:
    /// Whoever gets it may take the project out of it.
    void finished(const std::shared_ptr<instructor::desktop::FileReader::Found>& found);

private:
    Wanted wanted_; // Stays on this thread, because `tell` can hold things that belong to it
    std::optional<core::FileState> state_;
    QFutureWatcher<std::shared_ptr<Found>> reading_;
};

} // namespace instructor::desktop
