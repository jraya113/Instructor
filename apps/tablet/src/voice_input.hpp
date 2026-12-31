#pragma once

#include "voice_control.hpp"

#include <QStringList>
#include <QtQml/qqmlregistration.h>

namespace instructor::tablet {

/// Spoken commands for the screens, one signal for each
class VoiceInput : public shared::VoiceControl {
    Q_OBJECT
    QML_ELEMENT
    /// While a clip plays, the microphone hears it too. Then only "stop" counts.
    Q_PROPERTY(bool onlyStop MEMBER onlyStop_ NOTIFY onlyStopChanged)
    Q_PROPERTY(QStringList examples READ Examples CONSTANT)

public:
    explicit VoiceInput(QObject* parent = nullptr);

    [[nodiscard]] QStringList Examples() const;

    void Obey(const voice::Command& command);

signals:
    void onlyStopChanged();
    void nextWanted();
    void previousWanted();
    void stepWanted(int step); // From 1. 0 stands for the last one
    void playWanted();
    void stopWanted();
    void fitWanted();
    void zoomWanted(double factor);
    void turnWanted(double right, double down); // In shares of the height of the view
    void panelWanted(const QString& name);      // As in Main.qml. Empty for none
    void checkDone();
    void helpWanted();

private:
    bool onlyStop_ = false;
};

} // namespace instructor::tablet
