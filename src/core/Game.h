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

// How sure SSU is about what kind of program a game is (from Daniel).
enum class Platform {
    Unknown,         // nothing conclusive
    Windows,         // definitely: the launcher says so, or it has run under Proton/Wine
    PossiblyWindows, // only a hint, such as a .exe at the top of its folder
    Linux,           // a native Linux game
};

QString platformName(Platform platform);

// Install state: kept in memory only, never saved (spec 02 G6, R9).
enum class InstallState {
    Installed,
    UpdatePending, // an update is queued; the launcher isn't working on it yet
    Busy,          // the launcher is installing or updating it right now
};

QString installStateName(InstallState state);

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
    // The launcher that installs and updates the game (G3) is `launcher`;
    // these are the others listing it.
    QList<Launcher> alsoIn;
    // Other entries of the same launcher sharing this folder, e.g. Steam's
    // "Call of Duty: United Offensive" inside "Call of Duty": their store IDs.
    QStringList sharedStoreIds;

    // Set by readers for games that run through Steam and have no folder of
    // their own (Lutris's Steam games): merged into that Steam game.
    QString linkedSteamAppId;

    // The launcher column: the launcher's name, or "Shared" when several
    // launchers list the game (from Daniel; replaces "Steam (also Lutris)").
    QString launcherLabel() const;
    // Every launcher listing the game, the one that installs it first: "Steam, Lutris".
    QString launchersText() const;
};

// A stable key for a game across scans, for data SSU keeps per game (spec 06
// V12): "steam:<appid>", "heroic:<store>:<id>", "<launcher>:<id>" when the
// launcher gives an ID, else "folder:<install folder>".
QString gameKey(const Game &game);

} // namespace ssu
