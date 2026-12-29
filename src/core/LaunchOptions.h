#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace ssu {

// Spec 07 U3a: Steam launch options that make Proton or NVIDIA's driver
// replace upscalers when the game starts. Read only: SSU never writes launch
// options (D17).

// Every Steam game's launch options, by app ID, from each
// <steam root>/userdata/*/config/localconfig.vdf (the first non-empty wins).
QHash<QString, QString> readSteamLaunchOptions(const QString &steamRoot);

// One upgrade option found in a game's launch options.
struct LaunchUpgrade {
    QString variable;   // "PROTON_DLSS_UPGRADE", "PROTON_ENABLE_NGX_UPDATER", ...
    QStringList selectors; // the selectors it affects ("DLSS", "DLSS FG", "DLSS RR", "FSR", "XeSS", "XeSS FG")
    bool hasEffect = false; // false: the game's Proton doesn't support it
};
// The PROTON_*_UPGRADE and PROTON_ENABLE_NGX_UPDATER variables set to
// anything but 0 in `options`, for a game run by `compatTool`
// (Game::compatTool). PROTON_*_UPGRADE has an effect only on GE-Proton,
// Proton-CachyOS and Proton-EM (by name); PROTON_ENABLE_NGX_UPDATER on any Proton.
QList<LaunchUpgrade> findLaunchUpgrades(const QString &options, const QString &compatTool);
// The panel line for one (spec 07 U3a): "Proton replaces DLSS when the game
// starts (PROTON_DLSS_UPGRADE); this choice has no effect while that option
// is set." or "PROTON_DLSS_UPGRADE has no effect on Valve's Proton."
QString launchUpgradeText(const LaunchUpgrade &upgrade, const QString &selector);

} // namespace ssu
