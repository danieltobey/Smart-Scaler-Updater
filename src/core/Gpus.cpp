#include "Gpus.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace ssu {

GpuVendors readGpuVendors(const QString &sysRoot)
{
    GpuVendors gpus;
    // card0, card1, ...; not their connectors (card1-HDMI-A-1) or render nodes.
    static const QRegularExpression card(u"^card\\d+$"_s);
    const QDir drm(sysRoot + u"/class/drm"_s);
    const QStringList entries = drm.entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
    for (const QString &name : entries) {
        if (!card.match(name).hasMatch())
            continue;
        QFile file(drm.filePath(name + u"/device/vendor"_s));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        bool ok = false;
        const uint vendor = file.read(32).trimmed().toUInt(&ok, 0); // "0x10de"
        if (!ok)
            continue;
        switch (vendor) {
        case 0x10de: gpus.nvidia = true; break;
        case 0x1002: gpus.amd = true; break;
        case 0x8086: gpus.intel = true; break;
        default: break; // virtual and other cards: not a vendor SSU cares about
        }
    }
    return gpus;
}

} // namespace ssu
