#pragma once

#include "instructor/core/project.hpp"
#include "instructor/flexible/bending.hpp"

#include <QString>
#include <QWidget>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;
class QToolButton;

namespace instructor::desktop {

/// Says how one part can bend, and edits the shapes that it goes through in a step. The window shows the selected
/// shape in the 3D view, and gives back the points that the author drags there.
class FlexiblePage final : public QWidget {
    Q_OBJECT

public:
    using MeshOf = std::function<flexible::Mesh(const std::string& part)>;

    explicit FlexiblePage(MeshOf meshOf, QWidget* parent = nullptr);

    /// Edits this project from now on. It must live until the next call, or as long as the page.
    void SetProject(core::Project* project);
    /// What the page is about. `part` is empty when not exactly one part is selected.
    void ShowPart(const std::string& part, std::optional<std::size_t> step);

    /// Finds how the part can bend. No kind takes the one that fits best. Gives what went wrong, or nothing.
    QString LetBend(std::optional<core::FlexibleKind> kind);
    void LetNotBend(); // Keeps the shapes, in case the author wants them back

    [[nodiscard]] const std::string& Part() const { return part_; }
    /// The selected shape, ready for the 3D view. Nothing when none is selected.
    [[nodiscard]] std::optional<flexible::BentShape> Shown() const;

    // The points of the selected shape that the author can drag
    [[nodiscard]] std::vector<core::Vec3> Points() const;
    [[nodiscard]] double PointSize() const; // The radius of a ball that sticks out of the part
    [[nodiscard]] std::optional<std::size_t> ChosenPoint() const { return chosen_; }
    /// The number of the selected shape. -1 for none
    [[nodiscard]] int ChosenShape() const;
    void ChooseShape(int shape); // Or the last one, when there are fewer now
    void ChoosePoint(std::size_t point); // For "Add point" and "Remove point"
    /// `all` moves the others along.
    void MovePoint(std::size_t point, const core::Vec3& to, bool all);
    /// Checks the selected shape and the step again. Call it when someone else has changed the steps.
    void ShowProblem();
    void EndMove(); // Only now the project counts as edited, because that takes longer.

signals:
    void edited();
    /// Another part can bend, or in another way.
    void bendingChanged();
    /// Another shape is selected, or it has changed.
    void shownChanged();

private:
    [[nodiscard]] core::FlexiblePart* Flexible() const;
    [[nodiscard]] std::vector<core::PartShape>* Shapes() const; // Of the part in the step
    [[nodiscard]] core::PartShape* Selected() const;
    void MakeKindRow();
    void MakeShapeRows();
    void ChooseKind();
    void Fill();       // Everything
    void FillMenu();   // The shapes that fit the kind of the part
    void FillShapes(int current);
    void ShowSelected();
    [[nodiscard]] QString ProblemOfShape() const; // Such as a bend that is too tight
    [[nodiscard]] QString ProblemOfStep() const;  // Someone else bends the part at the same time.
    void AddShape(core::PartShape shape);
    void AddPoints(const QString& name, const std::vector<core::Vec3>& points);
    void RemoveShape();
    void MoveShape(int by);
    void PullEndBack(); // The last point, to where the part ends when it is too short to reach it
    void MakeConnectorRow();
    void FillConnectors();
    void FillConnectorMenu(); // The parts at the ends of the cable
    void Carry(const std::string& node, double place, bool isCarried); // With the cable
    void SetLength(double percent); // Of the selected shape
    void ShowLength();
    void AddPoint(); // Behind the chosen one
    void RemovePoint();

    MeshOf meshOf_;
    core::Project* project_ = nullptr;
    std::string part_;
    std::optional<std::size_t> step_;
    double thickness_ = 0.0;
    std::optional<std::size_t> chosen_;

    QLabel* name_ = nullptr;
    QComboBox* kind_ = nullptr;
    QComboBox* across_ = nullptr;
    QDoubleSpinBox* smallest_ = nullptr;
    QLabel* plugHelp_ = nullptr;
    QToolButton* connectors_ = nullptr; // Only for a cable
    QWidget* details_ = nullptr; // Only for a part that can bend
    QListWidget* shapes_ = nullptr;
    QLabel* ending_ = nullptr; // Says when the part does not end in its place
    QToolButton* add_ = nullptr;
    QPushButton* remove_ = nullptr;
    QPushButton* up_ = nullptr;
    QPushButton* down_ = nullptr;
    QDoubleSpinBox* height_ = nullptr;
    QDoubleSpinBox* length_ = nullptr;
    QComboBox* held_ = nullptr;
    QPushButton* addPoint_ = nullptr;
    QPushButton* removePoint_ = nullptr;
    QLabel* problem_ = nullptr;
};

} // namespace instructor::desktop
