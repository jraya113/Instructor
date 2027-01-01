#pragma once

#include "instructor/core/model.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/project_copy.hpp"
#include "instructor/core/result.hpp"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QLockFile>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Copies of work that is not saved, for after a crash or a power cut. docs/recovery.md has the design.
namespace instructor::desktop {

/// What a copy does not have in its project file
struct CopyInfo {
    QString name;     // Of the instruction, for the user
    QString original; // The file of the author. Empty when the instruction was never saved
    std::string mark; // Of that file as the author knew it, as core::MarkOf
    std::optional<core::ModelSource> source{}; // The project file has no link to a model on another drive.
    QDateTime time{};
};

/// A folder with a copy in it. Nobody else can open it while this object is there.
class KeptCopy {
public:
    /// A new folder in `place`. Null when that is not possible, and then `problem` says why.
    [[nodiscard]] static std::unique_ptr<KeptCopy> Make(const QString& place, QString& problem);
    /// Those in `place` that no running Author uses, the newest first
    [[nodiscard]] static std::vector<std::shared_ptr<KeptCopy>> LeftIn(const QString& place);

    /// The project file. Empty before the first Keep
    [[nodiscard]] QString File() const;
    [[nodiscard]] const CopyInfo& Info() const { return info_; }

    /// Where the next project file goes. The last one stays valid until Keep.
    [[nodiscard]] QString NextFile() const;
    /// The file at NextFile is whole now, and takes the place of the last one. Gives what went wrong, or nothing.
    [[nodiscard]] QString Keep(CopyInfo info);
    /// From now on, nobody is asked about this copy. Its files can still be there.
    void Invalidate();
    /// Removes the folder.
    void Remove();

private:
    explicit KeptCopy(const QString& folder);
    [[nodiscard]] bool Read();

    QString folder_;
    std::unique_ptr<QLockFile> lock_; // The system opens it again when the program ends, in whatever way.
    int number_ = 0; // Of the project file
    CopyInfo info_;
};

/// Keeps one copy of the project up to date while it has changes that are not saved.
class Recovery final : public QObject {
    Q_OBJECT

public:
    struct Now {
        const core::Project* project;
        CopyInfo info;
    };
    /// `now` gives the project when it is time for a copy. `pause` is the shortest time for that, in milliseconds.
    Recovery(QString place, int pause, std::function<Now()> now, QObject* parent);
    ~Recovery() override;

    [[nodiscard]] const QString& Place() const { return place_; }

    /// The project has changes that are not saved, and maybe one more now.
    void Changed();
    /// There is nothing to lose any more. Removes the copy.
    void Forget();
    /// Goes on with a copy from before, which the author has opened.
    void Adopt(std::shared_ptr<KeptCopy> copy);

signals:
    /// Why changes cannot be kept. Empty when they can again.
    void problemChanged(const QString& problem);

private:
    void Write();
    void Finish(); // Of the writing
    void Tell(const QString& problem);

    QString place_;
    int pause_;
    std::function<Now()> now_;
    QTimer timer_; // Until the next copy
    core::ProjectCopier copier_;
    std::shared_ptr<KeptCopy> copy_; // Null without changes
    QFutureWatcher<core::Result<bool>> writing_;
    bool isWanted_ = false; // What is being written
    CopyInfo writtenInfo_;
    QElapsedTimer took_;
    QString problem_;
};

} // namespace instructor::desktop
