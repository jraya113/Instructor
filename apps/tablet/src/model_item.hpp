#pragma once

#include "player.hpp"

#include <QQuickVTKItem.h>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace instructor::viewer {
class ModelView;
}

namespace instructor::tablet {

/// The 3D model on the screen. It shows the step that the player is at.
///
/// VTK's objects belong to the thread that draws, so each change goes there as a function.
class ModelItem : public QQuickVTKItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(instructor::tablet::Player* player READ GetPlayer WRITE SetPlayer NOTIFY playerChanged)

public:
    explicit ModelItem(QQuickItem* parent = nullptr);

    [[nodiscard]] Player* GetPlayer() const { return player_; }
    void SetPlayer(Player* player);

    // Lengths are in points of the screen.
    Q_INVOKABLE void turn(double dx, double dy);
    Q_INVOKABLE void move(double dx, double dy);
    Q_INVOKABLE void zoom(double factor);
    Q_INVOKABLE void fit();

    vtkUserData initializeVTK(vtkRenderWindow* window) override;

signals:
    void playerChanged();

private:
    void Change(std::function<void(viewer::ModelView&)> change);
    void ShowProject();
    void ShowStep();

    Player* player_ = nullptr;
};

} // namespace instructor::tablet
