#pragma once

#include "checklist_runner.hpp"
#include "player.hpp"
#include "preview_mode.hpp"

#include <QLocalSocket>
#include <QObject>
#include <QPointer>
#include <QtQml/qqmlregistration.h>

#include <optional>

namespace instructor::tablet {

/// Shows what Author wants to see, when this program is its preview. Does nothing otherwise. See docs/preview.md.
class PreviewLink : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool active READ IsActive CONSTANT)
    Q_PROPERTY(instructor::tablet::Player* player READ GetPlayer WRITE SetPlayer NOTIFY playerChanged)
    Q_PROPERTY(instructor::tablet::ChecklistRunner* checklists READ Checklists WRITE SetChecklists NOTIFY checklistsChanged)

public:
    explicit PreviewLink(QObject* parent = nullptr);
    ~PreviewLink() override;

    [[nodiscard]] static bool IsActive() { return shared::IsPreview(); }
    [[nodiscard]] Player* GetPlayer() const { return player_; }
    void SetPlayer(Player* player);
    [[nodiscard]] ChecklistRunner* Checklists() const { return checklists_; }
    void SetChecklists(ChecklistRunner* checklists);

signals:
    void playerChanged();
    void checklistsChanged();
    void requested();  // Author wants to see something, so the window has to come to the front.
    void authorLeft(); // Author has closed.

private:
    void Read();
    void OpenNewest(); // Once the player has time
    void ShowStep();   // Of the file that the player has opened

    QPointer<Player> player_;
    QPointer<ChecklistRunner> checklists_;
    QLocalSocket author_;
    std::optional<shared::PreviewRequest> waiting_; // Not opened yet. A newer one replaces it.
    std::optional<int> step_;                       // To show, once its file is read
};

} // namespace instructor::tablet
