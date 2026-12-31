#pragma once

#include "instructor/core/look.hpp"
#include "player.hpp"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace instructor::tablet {

/// How the screens look. The instruction brings the look that its author chose. Whoever uses the device can change
/// each part of it here, for all instructions, and that is remembered. Theme.qml gives the result to the screens.
class Appearance : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(instructor::tablet::Player* player READ Source WRITE SetPlayer NOTIFY playerChanged)
    // What was chosen on this device. Empty texts stand for what the instruction has.
    Q_PROPERTY(QString scheme READ Scheme WRITE SetScheme NOTIFY changed)
    Q_PROPERTY(QString mainColor READ MainColor WRITE SetMainColor NOTIFY changed)
    Q_PROPERTY(QString font READ Font WRITE SetFont NOTIFY changed)
    Q_PROPERTY(int textPercent READ TextPercent WRITE SetTextPercent NOTIFY changed)
    // What can be chosen. Each but the fonts has a name and a value.
    Q_PROPERTY(QVariantList schemes READ Schemes CONSTANT)
    Q_PROPERTY(QVariantList mainColors READ MainColors NOTIFY changed)
    Q_PROPERTY(QStringList fonts READ Fonts CONSTANT)
    // The result
    Q_PROPERTY(QVariantMap colors READ Colors NOTIFY changed)
    Q_PROPERTY(QString family READ Family NOTIFY changed)
    Q_PROPERTY(double textScale READ TextScale NOTIFY changed)

public:
    explicit Appearance(QObject* parent = nullptr);

    [[nodiscard]] Player* Source() const { return player_; }
    void SetPlayer(Player* player);

    [[nodiscard]] QString Scheme() const { return scheme_; } // The ID of a core::ReadyLook
    void SetScheme(const QString& scheme);
    [[nodiscard]] QString MainColor() const { return mainColor_; }
    void SetMainColor(const QString& color);
    [[nodiscard]] QString Font() const { return font_; }
    void SetFont(const QString& font);
    [[nodiscard]] int TextPercent() const { return textPercent_; } // Of the size that the instruction has
    void SetTextPercent(int percent);

    [[nodiscard]] static QVariantList Schemes();
    [[nodiscard]] QVariantList MainColors() const; // Only those that stand out in the current colors
    [[nodiscard]] static QStringList Fonts();

    [[nodiscard]] QVariantMap Colors() const { return colors_; }
    [[nodiscard]] QString Family() const;
    [[nodiscard]] double TextScale() const;

signals:
    void playerChanged();
    void changed();

private:
    /// Takes over a value, remembers it, and shows the result.
    template <typename Value>
    void Choose(Value& current, const Value& wanted, const char* setting);
    void Update();
    [[nodiscard]] core::Look OfInstruction() const;
    [[nodiscard]] core::Look LookWithoutMainColor() const;
    [[nodiscard]] core::Look ShownLook() const;

    QPointer<Player> player_;
    QString scheme_;
    QString mainColor_;
    QString font_;
    int textPercent_ = 100;
    QVariantMap colors_; // Kept, because every text on the screen asks for them
};

} // namespace instructor::tablet
