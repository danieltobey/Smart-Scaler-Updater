#pragma once

#include "KeyValues.h"
#include "LauncherReader.h"

#include <QHash>

#include <optional>

namespace ssu {

// Steam's per-game compatibility tool choices (config/config.vdf).
struct SteamCompatTools {
    QHash<QString, QString> byAppId; // app ID -> tool name
    QString defaultTool;             // entry "0": the tool for all other Windows games

    static SteamCompatTools read(const QString &steamRoot);
};

// A manifest's StateFlags read as flags (spec 02 R9). Unrecognised or
// incomplete states count as installing or updating.
InstallState steamInstallState(const QString &stateFlags);
// What Steam records for a game now (spec 07 U6: Upgrade games run on the
// saved scan checks it first): the StateFlags of the app's manifest beside
// its folder (<library>/steamapps/common/<dir> ->
// <library>/steamapps/appmanifest_<appId>.acf). Nothing when that can't be read.
std::optional<InstallState> readSteamInstallState(const QString &gameFolder, const QString &appId);

// Steam games: libraryfolders.vdf -> every library -> appmanifest_*.acf.
class SteamReader : public LauncherReader {
public:
    using LauncherReader::LauncherReader;
    Launcher launcher() const override { return Launcher::Steam; }
    QList<Game> read() override;
    QStringList watchPaths() const override { return m_watch; }

    // Every library's "steamapps/common" folder found by the last read
    // (searched in compatibility mode, spec 02 G1).
    QStringList commonFolders() const { return m_common; }

private:
    void readLibrary(const QString &library, const SteamCompatTools &tools, QList<Game> &games);

    QStringList m_watch;
    QStringList m_common;
};

// Non-Steam games added to Steam: userdata/*/config/shortcuts.vdf.
class SteamShortcutReader : public LauncherReader {
public:
    using LauncherReader::LauncherReader;
    Launcher launcher() const override { return Launcher::SteamShortcut; }
    QList<Game> read() override;
    QStringList watchPaths() const override { return m_watch; }

private:
    QStringList m_watch;
};

} // namespace ssu
