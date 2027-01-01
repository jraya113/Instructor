#pragma once

#include "instructor/core/model_link.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/project_file.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QString>

#include <memory>
#include <optional>

namespace instructor::cad {
struct ModelCheck;
}

namespace instructor::desktop {

/// Compares the model of an instruction with the file that it came from, in the background. See docs/model_link.md.
class ModelWatch final : public QObject {
    Q_OBJECT

public:
    /// Looks at the project as it is at each call, so it has to stay where it is.
    ModelWatch(const core::Project& project, QObject* parent);
    ~ModelWatch() override;

    /// The project has another model or another link now. A comparison that is still running does not count any more.
    void Start();
    /// Goes up with each Start
    [[nodiscard]] int Number() const { return number_; }

    /// Remembers how the file of the model is now.
    void LookAtFile();
    /// Whether the file was there when it was last looked at
    [[nodiscard]] bool IsFileThere() const { return fileState_.has_value(); }
    /// Whether the file is another one since it was last looked at. False without a link
    [[nodiscard]] bool HasFileChanged() const;

    /// Begins to compare. Does nothing without a link. `wasAsked` comes back with `finished`.
    void Check(bool wasAsked);

signals:
    /// What the author should know for a moment
    void message(const QString& text);
    /// The comparison has ended, and the project still has the same model and link.
    void finished(const std::shared_ptr<instructor::cad::ModelCheck>& check, bool wasAsked);

private:
    void Finish();

    const core::Project& project_;
    QFutureWatcher<std::shared_ptr<cad::ModelCheck>> checking_;
    std::optional<core::FileState> fileState_; // When it was last looked at
    int number_ = 0;
    int checkedNumber_ = 0; // The one that is being compared
    bool wasAsked_ = false;
};

} // namespace instructor::desktop
