#pragma once

#include "Catalogue.h"
#include "LibraryRecords.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace ssu {

// One copy of a catalogue library inside a game folder (spec 03).
struct LibraryFile {
    QString relativePath; // from the game folder, "/"-separated
    const CatalogueEntry *entry = nullptr;
    qint64 size = 0;
    qint64 modified = 0;
    std::optional<Version> version; // empty: unknown (never compared as older, L3)
    QString versionError;
    std::optional<Version> original;
    QString originalSource; // "DLSS Updater backup", "first seen"
    // An NVIDIA development build (PDB path in a "_develop" folder, spec 05
    // S4.4), which shows a watermark in game (spec 07 U7).
    bool developmentBuild = false;
    // Set when this scan found the version lower than last time (L7): the
    // version it went down from.
    std::optional<Version> wentDownFrom;

    // The folder the file is in, relative to the game folder ("" for the top).
    QString folder() const;
    QString shortVersion() const;
};

struct GameLibraries {
    QList<LibraryFile> files;
    // A library's version went down, or a file SSU installed was replaced (L7).
    bool changedByGameUpdate = false;
    // Spec 07 U4.1: anti-cheats found by the folder check (findAntiCheatFiles),
    // filled after the library scan and saved in the last scan.
    QStringList antiCheatFiles;
    // The game folder scanned (canonical), and the records to save for it:
    // pass both to LibraryRecords::replaceGame.
    QString root;
    QHash<QString, LibraryRecord> records;

    bool isEmpty() const { return files.isEmpty(); }
    // Folders holding libraries, one line each in the Games table (L5).
    QStringList folders() const;
    // The file shown in a Games table column (L9): the highest version among
    // that column's files in `folder`, or in the whole game when null.
    const LibraryFile *columnFile(const QString &column, const QString *folder = nullptr) const;
    // Its short version, "unknown" if none is known, empty if no such file.
    QString columnText(const QString &folder, const QString &column) const;
    // Tooltip for that cell: the original version when it differs.
    QString columnOriginal(const QString &folder, const QString &column) const;
};

// Finds catalogue libraries anywhere in a game folder and reads their versions.
// Read-only: files are only opened for reading, never run or changed (item 5).
class LibraryScanner {
public:
    // `store` holds what was seen last time and may be null (every version is
    // read). It is only read, so several scanners may share it across threads.
    LibraryScanner(const Catalogue &catalogue, const LibraryRecords *store);

    GameLibraries scan(const QString &gameFolder) const;

    // True if the folder holds a catalogue library at any depth (spec 03 L8).
    // Stops at the first one.
    static bool containsLibrary(const QString &folder, const Catalogue &catalogue);

private:
    const Catalogue &m_catalogue;
    const LibraryRecords *m_store;
};

} // namespace ssu
