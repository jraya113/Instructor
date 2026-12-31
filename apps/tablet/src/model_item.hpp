#pragma once

#include "player.hpp"

#include <QQuickVTKItem.h>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace instructor::tablet {

class ViewHolder;

/// The 3D model on the screen. It shows the step that the player is at.
///
/// VTK's objects belong to the thread that draws, so each change goes there as a function.
class ModelItem : public QQuickVTKItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(instructor::tablet::Player* player READ GetPlayer WRITE SetPlayer NOTIFY playerChanged)
    /// How far the movement of the step has come, from 0 to 1, where all parts are in place and in shape
    Q_PROPERTY(double arrival READ Arrival WRITE SetArrival NOTIFY arrivalChanged)

public:
    explicit ModelItem(QQuickItem* parent = nullptr);

    [[nodiscard]] Player* GetPlayer() const { return player_; }
    void SetPlayer(Player* player);
    [[nodiscard]] double Arrival() const { return arrival_; }
    void SetArrival(double arrival);

    /// How many movements the step has, one after the other. At least 1. Each should take the same time.
    Q_INVOKABLE int legs() const;

    // Lengths are in points of the screen.
    Q_INVOKABLE void turn(double dx, double dy);
    Q_INVOKABLE void move(double dx, double dy);
    Q_INVOKABLE void zoom(double factor);
    Q_INVOKABLE void fit();
    Q_INVOKABLE void home(); // The direction from which the model was shown first
    /// Looks which part is there, and then emits partFound when there is one.
    Q_INVOKABLE void findPart(double x, double y);

    vtkUserData initializeVTK(vtkRenderWindow* window) override;

signals:
    void playerChanged();
    void arrivalChanged();
    void partFound(const QString& name);

protected:
    void itemChange(ItemChange change, const ItemChangeData& data) override;

private:
    [[nodiscard]] double PixelRatio() const; // Pixels of the screen for one point
    void Change(std::function<void(ViewHolder&)> change);
    void ShowProject();
    void ShowStep();

    Player* player_ = nullptr;
    double arrival_ = 1.0;
};

} // namespace instructor::tablet
