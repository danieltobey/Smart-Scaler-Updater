#pragma once

#include <QList>
#include <QString>

namespace ssu {

// Ordered by ownership: when two launchers list the same folder, the one
// earlier here owns the game (spec 02 G3).
enum class Launcher {
    Steam,
    Heroic,
    Bottles,
    Faugus,
    Lutris,
    SteamShortcut,
    FolderSearch,
};

QString launcherName(Launcher launcher);

enum class Platform { Unknown, Windows, Native };

// Installing or updating: kept in memory only, never saved (spec 02 G6).
enum class InstallState { Installed, Busy };

// One installed game (spec 02 G6).
struct Game {
    QString name;
    Launcher launcher = Launcher::Steam;
    QString store;   // for Heroic: "Epic", "GOG", "Amazon" or "Sideloaded"
    QString storeId; // Steam app ID, Epic app name, ...
    QString folder;  // canonical install folder
    Platform platform = Platform::Unknown;
    QString compatTool; // Proton/Wine build, if any
    InstallState installState = InstallState::Installed;
    QList<Launcher> alsoIn; // other launchers listing the same game (G3)
    // Other entries of the same launcher sharing this folder, e.g. Steam's
    // "Call of Duty: United Offensive" inside "Call of Duty": their store IDs.
    QStringList sharedStoreIds;

    // Set by readers for games that run through Steam and have no folder of
    // their own (Lutris's Steam games): merged into that Steam game.
    QString linkedSteamAppId;

    // "Steam (also Lutris)"
    QString launcherLabel() const;
};

} // namespace ssu
