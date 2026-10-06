#pragma once

#include "Catalogue.h"
#include "Game.h"
#include "LibraryScanner.h"
#include "LibraryRecords.h"

#include <QDateTime>
#include <QList>
#include <optional>

namespace ssu {

// A game and the libraries found in its folder: one Games table row.
struct ScannedGame {
    Game game;
    GameLibraries libraries;
};

// Scans every game's folder for libraries, one game per thread-pool task
// (spec 03 design notes). Messages are logged with the game as their source.
// With a store, versions of unchanged files come from it, and it is updated
// and saved afterwards. Blocks until done; call from a thread that isn't one
// of the global pool's.
QList<ScannedGame> scanLibraries(const QList<Game> &games, const Catalogue &catalogue, LibraryRecords *store);

// The games found by the last scan, shown at start (spec 04 W4). Install state
// is never saved (spec 02 item 8): loaded games are not checked since.
struct LastScan {
    QDateTime time;
    QList<ScannedGame> games;

    static QString defaultPath();
    bool save(const QString &path) const;
    // Nothing if there is no saved scan or it can't be read.
    static std::optional<LastScan> load(const QString &path, const Catalogue &catalogue);
};

} // namespace ssu
