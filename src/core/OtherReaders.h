#pragma once

#include "LauncherReader.h"

namespace ssu {

// Heroic (native and Flatpak): Epic (legendary), GOG, Amazon (nile) and
// sideloaded games, with each game's Wine/Proton from GamesConfig.
class HeroicReader : public LauncherReader {
public:
    using LauncherReader::LauncherReader;
    Launcher launcher() const override { return Launcher::Heroic; }
    QList<Game> read() override;
    QStringList watchPaths() const override { return m_watch; }

    // Heroic's default install folders (searched in compatibility mode).
    QStringList installFolders() const { return m_installFolders; }

private:
    void readConfig(const QString &config, QList<Game> &games);

    QStringList m_watch;
    QStringList m_installFolders;
};

// Lutris: pga.db (opened read-only) and each game's .yml.
class LutrisReader : public LauncherReader {
public:
    using LauncherReader::LauncherReader;
    Launcher launcher() const override { return Launcher::Lutris; }
    QList<Game> read() override;
    QStringList watchPaths() const override { return m_watch; }

private:
    QStringList m_watch;
};

// Bottles (Flatpak or native): each bottle's bottle.yml programs.
class BottlesReader : public LauncherReader {
public:
    using LauncherReader::LauncherReader;
    Launcher launcher() const override { return Launcher::Bottles; }
    QList<Game> read() override;
    QStringList watchPaths() const override { return m_watch; }

private:
    QStringList m_watch;
};

// Faugus Launcher: games.json.
class FaugusReader : public LauncherReader {
public:
    using LauncherReader::LauncherReader;
    Launcher launcher() const override { return Launcher::Faugus; }
    QList<Game> read() override;
    QStringList watchPaths() const override { return m_watch; }

private:
    QStringList m_watch;
};

} // namespace ssu
