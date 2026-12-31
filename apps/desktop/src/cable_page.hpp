#pragma once

#include "instructor/core/project.hpp"

#include <QString>
#include <QWidget>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;

namespace instructor::desktop {

/// Draws cables that the CAD model leaves out. The author clicks on the places where a cable runs, and can drag them
/// later. With its second point, the cable becomes a part of the model. The window shows it in the 3D view.
class CablePage final : public QWidget {
    Q_OBJECT

public:
    explicit CablePage(QWidget* parent = nullptr);

    /// Edits this project from now on. It must live until the next call, or as long as the page.
    void SetProject(core::Project* project);
    /// What the page is about. Empty, or the ID of another part, for none.
    void ShowCable(const std::string& id);
    void ShowAgain(); // After undo or redo changed the project. Ends the drawing
    /// Starts a cable without points, and lets the author draw it.
    void NewCable();
    void RemoveCable(); // The one that the page shows

    /// The ID of the cable. Empty for none, and for a new one that has no second point yet.
    [[nodiscard]] const std::string& Cable() const { return cable_; }
    /// True while clicks in the 3D view add points.
    [[nodiscard]] bool IsDrawing() const;
    void StopDrawing();
    /// The cable that the author is drawing
    struct Drawn {
        std::string id; // Empty before it has a second point
        core::DrawnCable cable;
    };
    [[nodiscard]] std::optional<Drawn> Drawing() const;
    /// Lets the author draw this cable further. When it is gone, a new one begins at the first point of `before`.
    void GoOnDrawing(const std::string& id, const core::DrawnCable& before);
    /// Removes the only point of a new cable. False when there is none.
    bool TakeBackFirstPoint();
    /// Adds a point at the end. `outward` is the direction away from the surface that it is on, with the length 1, so
    /// that the cable lies on the surface and not in it. Zero for a place beside the model.
    void AddPlace(const core::Vec3& place, const core::Vec3& outward);

    // The points that the author can drag
    [[nodiscard]] std::vector<core::Vec3> Points() const;
    [[nodiscard]] double PointSize() const; // The radius of a ball that sticks out of the cable
    [[nodiscard]] std::optional<std::size_t> ChosenPoint() const { return chosen_; }
    void ChoosePoint(std::size_t point); // For "Add point" and "Remove point"
    /// `all` moves the others along.
    void MovePoint(std::size_t point, const core::Vec3& to, bool all);
    void EndMove(); // Only now the project counts as edited, because that takes longer.

signals:
    /// The shape or the color of the cable has changed. It can be new.
    void cableChanged(const QString& id);
    /// The list of cables or their names have changed. The steps can have lost parts.
    void cablesChanged();
    /// Other points are there, or another one is chosen, or drawing has begun or ended.
    void pointsChanged();
    /// The author chose this cable in the list. Empty for none.
    void chosen(const QString& id);
    void edited();

private:
    void MakeList();
    void MakeValues();
    void MakePointButtons();
    [[nodiscard]] core::Node* Node() const; // Of the cable
    void Fill();
    void FillList();
    void ShowState(); // Its length, what is wrong with it, and what can be done
    [[nodiscard]] QString Problem() const;
    /// Gives the project the route and the thickness. The first time, that adds the cable. False when it cannot be made.
    bool Apply();
    void ChooseColor();
    void Rename(int row);
    void AddPoint(); // Behind the chosen one
    void RemovePoint();

    core::Project* project_ = nullptr;
    std::string cable_;
    core::DrawnCable now_; // Also while it has no second point yet
    core::Color color_;
    std::optional<std::size_t> chosen_;
    QString failure_; // Why the cable could not be made

    QListWidget* cables_ = nullptr;
    QPushButton* remove_ = nullptr;
    QWidget* details_ = nullptr; // Only with a cable, or while one is drawn
    QDoubleSpinBox* thickness_ = nullptr;
    QPushButton* colorButton_ = nullptr;
    QPushButton* draw_ = nullptr; // Stays down while clicks add points
    QPushButton* addPoint_ = nullptr;
    QPushButton* removePoint_ = nullptr;
    QLabel* state_ = nullptr;
};

} // namespace instructor::desktop
