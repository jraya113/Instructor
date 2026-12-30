#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <set>
#include <string>

namespace instructor::tablet {

class MediaImages;

/// Goes through the steps of a work instruction. The screens show its properties and call its functions.
class Player : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool busy READ IsBusy NOTIFY busyChanged)
    Q_PROPERTY(bool hasProject READ HasProject NOTIFY projectChanged)
    Q_PROPERTY(QString title READ Title NOTIFY projectChanged)
    Q_PROPERTY(QString problem READ Problem NOTIFY problemChanged)
    Q_PROPERTY(int count READ Count NOTIFY projectChanged)
    Q_PROPERTY(int step READ Step NOTIFY stepChanged)
    Q_PROPERTY(QString stepTitle READ StepTitle NOTIFY stepChanged)
    Q_PROPERTY(QString text READ Text NOTIFY stepChanged)
    Q_PROPERTY(QVariantList tools READ Tools NOTIFY stepChanged)
    Q_PROPERTY(QVariantList notes READ Notes NOTIFY stepChanged)
    Q_PROPERTY(QVariantList pictures READ Pictures NOTIFY stepChanged)
    Q_PROPERTY(bool hasWarning READ HasWarning NOTIFY stepChanged)

public:
    explicit Player(QObject* parent = nullptr);
    ~Player() override;

    /// Reads a project in the background. A model without steps gets one for each part.
    Q_INVOKABLE void open(const QUrl& file);
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

    void ShowProject(core::Project project);

    [[nodiscard]] bool IsBusy() const { return reading_.isRunning(); }
    [[nodiscard]] bool HasProject() const { return project_ != nullptr; }
    [[nodiscard]] QString Title() const;
    [[nodiscard]] QString Problem() const { return problem_; }
    [[nodiscard]] int Count() const;
    [[nodiscard]] int Step() const { return Count() > 0 ? static_cast<int>(position_) + 1 : 0; } // From 1, or 0 without steps
    [[nodiscard]] QString StepTitle() const;
    [[nodiscard]] QString Text() const;
    [[nodiscard]] QVariantList Tools() const; // Each with name, setting and count
    [[nodiscard]] QVariantList Notes() const; // Each with kind and text
    [[nodiscard]] QVariantList Pictures() const; // Each with source and caption
    [[nodiscard]] bool HasWarning() const;    // Or a caution

    /// Null without a project. It stays as it is while someone holds it.
    [[nodiscard]] std::shared_ptr<const core::Project> Project() const { return project_; }
    [[nodiscard]] std::set<std::string> MissingParts() const;
    [[nodiscard]] std::set<std::string> NewParts() const;

signals:
    void busyChanged();
    void projectChanged();
    void stepChanged();
    void problemChanged();

private:
    [[nodiscard]] const core::Step* Current() const;
    void GoTo(std::size_t position);
    void SetProblem(const QString& problem);

    std::shared_ptr<const core::Project> project_;
    std::size_t position_ = 0;
    int projectNumber_ = 0;         // Counts the projects that were opened
    MediaImages* images_ = nullptr; // Belongs to the QML engine. Null without one, as in tests
    QString problem_;
    QFutureWatcher<core::Result<core::Project>> reading_;
};

} // namespace instructor::tablet
