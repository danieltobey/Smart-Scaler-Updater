#pragma once

#include "Catalogue.h"
#include "Game.h"
#include "LauncherReader.h"

#include <QHash>
#include <QList>
#include <QStringList>
#include <memory>

namespace ssu {

struct DiscoveryOptions {
    QString home;                   // the user's home folder (a fixture in tests)
    bool compatibilityMode = false; // also search the default places (spec 02 G1)
    QStringList extraFolders;       // always searched (G4)
};

// A place searched for games: compatibility mode's default places and the
// extra game folders (spec 02 items 12-13, spec 03 L8).
struct SearchPlace {
    QString path;
    bool extra = false; // an extra game folder (may itself be one game)
};

// Builds the one list of installed games (spec 02). Nothing is read until
// scan() is called: calling it is the caller's permission (item 1).
class Discovery {
public:
    Discovery(DiscoveryOptions options, const Catalogue &catalogue);
    ~Discovery();

    // Reads every launcher and searches every place.
    QList<Game> scan();
    // Re-reads one launcher only (item 11) and returns the merged list.
    QList<Game> rescanLauncher(Launcher launcher);
    // Re-searches after a change at `folder`, anywhere inside a search place:
    // only the game folder holding it, or the place if its own list changed (item 14).
    QList<Game> researchFolder(const QString &folder);

    QList<Game> games() const { return m_merged; }
    QHash<Launcher, QStringList> launcherWatchPaths() const;
    QList<SearchPlace> searchPlaces() const { return m_places; }

private:
    void readLauncher(LauncherReader &reader);
    void updatePlaces();
    void searchPlace(const SearchPlace &place);
    void searchCandidate(const QString &folder);
    void merge();

    DiscoveryOptions m_options;
    const Catalogue &m_catalogue;
    std::vector<std::unique_ptr<LauncherReader>> m_readers;
    QHash<Launcher, QList<Game>> m_byLauncher;
    QList<SearchPlace> m_places;
    QHash<QString, Game> m_searched; // found by searching, by canonical folder
    QList<Game> m_merged;
    bool m_hasMerged = false; // additions are logged from the second merge on
};

} // namespace ssu
