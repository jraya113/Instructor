#pragma once

#include <QList>
#include <QNetworkInterface>
#include <QString>

namespace instructor::desktop {

struct Network {
    QString name;
    QString address; // Of this computer in it
};

/// What Qt knows about one network that this computer is connected to
struct Adapter {
    QString name; // As people see it in the settings of the system
    QString address;
    QNetworkInterface::InterfaceType type = QNetworkInterface::Unknown;
    QString hardware;         // The address of the network card, such as "3C:7C:3F:12:34:56"
    bool isPointToPoint = false;
    int prefixLength = 24;    // How many bits of the address all devices in the network share
};

/// Whether tablets and phones in the same building can probably reach this computer there. They cannot through a VPN or the
/// network of a virtual machine. A guess, because Windows shows many of these as ordinary network cards.
[[nodiscard]] bool IsForDevicesNearby(const Adapter& adapter);

/// The private networks that this computer is connected to. Those for devices nearby come first.
[[nodiscard]] QList<Network> PrivateNetworks();

} // namespace instructor::desktop
