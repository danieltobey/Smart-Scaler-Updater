#pragma once

#include <QString>

namespace ssu {

// Spec 07 U5: the graphics cards' vendors, read from
// <sysRoot>/class/drm/card*/device/vendor (readable inside the Flatpak).
struct GpuVendors {
    bool nvidia = false; // 0x10de
    bool amd = false;    // 0x1002
    bool intel = false;  // 0x8086
    bool any() const { return nvidia || amd || intel; }
    // DLSS, DLSS FG and DLSS RR are upgraded and downloaded only with an
    // NVIDIA card; with no readable card at all nothing is skipped.
    bool canUseDlss() const { return nvidia || !any(); }
};

GpuVendors readGpuVendors(const QString &sysRoot = QStringLiteral("/sys"));

} // namespace ssu
