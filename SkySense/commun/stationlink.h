#pragma once
#include <QElapsedTimer>
#include <QString>

// Shared by the dashboard and station list on the Qt GUI thread.
namespace StationLink {
inline QElapsedTimer lastReading, usbLoss;
inline bool pendingLoss=false;
// A confirmed unplug overrides the last Oracle sample until it expires.
// A new committed frame clears this override immediately.
inline bool recentlyUnplugged() { return usbLoss.isValid() && usbLoss.elapsed()<6500; }
inline bool markUsbLost() {
    if(!lastReading.isValid()) return false;
    lastReading.invalidate();
    usbLoss.restart();
    pendingLoss=true;
    return true;
}
inline QString arianaId() { return QStringLiteral("STN-aa217570bc284c3c872473416a"); }
inline void disconnectSensor() { lastReading.invalidate(); }
inline void reading(const QString &serial, const QString &station) {
    if (serial == QStringLiteral("SENSOR_USB_SERIAL_TO_SET") && station == arianaId()) {
        usbLoss.invalidate();
        pendingLoss=false;
        lastReading.restart();
    }
}
inline QString onlineId() {
    return lastReading.isValid() && lastReading.elapsed() < 6000 ? arianaId() : QString();
}
inline bool connected(const QString &id, const QString &liveId) {
    return !liveId.isEmpty() && id == liveId;
}
}
