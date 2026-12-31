#include "networks.hpp"

#include "instructor/share/server.hpp"

#include <algorithm>
#include <array>

namespace instructor::desktop {

namespace {

// How the addresses of network cards begin that only exist as software
constexpr std::array kVirtualCards{"00:FF:",    // TAP, of OpenVPN and others
                                   "00:15:5D:", // Hyper-V and WSL
                                   "00:05:69:", "00:0C:29:", "00:1C:14:", "00:50:56:", // VMware
                                   "0A:00:27:", "08:00:27:", // VirtualBox
                                   "00:05:9A:", // Cisco AnyConnect
                                   "02:42:"};   // Docker
constexpr std::array kVirtualNames{"vpn", "virtual", "vethernet", "vmware", "vmnet", "virbr", "docker", "wsl", "tap", "tun", "wireguard", "tailscale", "zerotier"};
constexpr int kAlone = 31; // Such a long prefix leaves no room for tablets.

} // namespace

bool IsForDevicesNearby(const Adapter& adapter) {
    const bool isCard = adapter.type == QNetworkInterface::Ethernet || adapter.type == QNetworkInterface::Wifi;
    const bool hasNobody = adapter.isPointToPoint || adapter.prefixLength >= kAlone || adapter.address.startsWith(QLatin1String("169.254."));
    return isCard && !hasNobody &&
           std::ranges::none_of(kVirtualCards, [&](const char* start) { return adapter.hardware.startsWith(QLatin1String(start), Qt::CaseInsensitive); }) &&
           std::ranges::none_of(kVirtualNames, [&](const char* part) { return adapter.name.contains(QLatin1String(part), Qt::CaseInsensitive); });
}

QList<Network> PrivateNetworks() {
    QList<Network> nearby;
    QList<Network> others;
    for (const auto& network : QNetworkInterface::allInterfaces()) {
        const auto flags = network.flags();
        if (!flags.testFlag(QNetworkInterface::IsRunning) || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }
        for (const auto& entry : network.addressEntries()) {
            const QString address = entry.ip().toString();
            if (share::IsPrivateAddress(address.toStdString())) {
                const Adapter adapter{network.humanReadableName(), address, network.type(), network.hardwareAddress(),
                                      flags.testFlag(QNetworkInterface::IsPointToPoint), entry.prefixLength()};
                (IsForDevicesNearby(adapter) ? nearby : others).push_back({adapter.name, address});
            }
        }
    }
    return nearby + others;
}

} // namespace instructor::desktop
