#pragma once

#include "Version.h"

#include <QFileDevice>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QString>
#include <QStringList>
#include <optional>

namespace ssu {

// The original of one upscaler file in a game (spec 06 V6), and what SSU last
// wrote in its place.
struct KeptOriginal {
    QString relativePath; // in the game folder, "/"-separated
    bool absent = false;  // no file was there: SSU added it, and Original removes it
    QString sha256;       // of the kept file (hex), empty when absent
    qint64 size = 0;
    qint64 modified = 0; // ms since the epoch, restored with the file
    QFileDevice::Permissions permissions;
    std::optional<Version> version;
    QString source; // "game" or "DLSS Updater backup"
    // The file SSU last put there, to tell it from a game update (V8). Empty
    // while the game has its original.
    QString installedSha256;
    qint64 installedSize = 0;
    qint64 installedModified = 0;
};

// The only files SSU keeps from games: their original upscaler files (spec 06
// V6, D16). Stored once per content under <root>/files/<sha256>, as a hard link
// to the game's file when both are on one file system (no extra space), a copy
// otherwise. An index (<root>/index.json) records each game's originals.
// Thread-safe.
class Originals {
public:
    // `hardLinks` false always copies (tests of the other-drive case).
    explicit Originals(QString root, bool hardLinks = true);

    // Default location: "originals" in SSU's data folder.
    static QString defaultRoot();
    QString root() const { return m_root; }

    bool load();
    bool save() const;

    std::optional<KeptOriginal> find(const QString &gameKey, const QString &relativePath) const;
    QList<KeptOriginal> forGame(const QString &gameKey) const;
    QStringList games() const;
    QString filePath(const KeptOriginal &original) const;

    // Keeps the original of `relativePath` unless one is kept already: the
    // DLSS Updater backup beside it (`<name>.dlsss`, never changed), else the
    // file itself, else "absent". The kept file is checked against its
    // checksum and the index saved before this returns true.
    bool keep(const QString &gameKey, const QString &gameFolder, const QString &relativePath,
              QString *error = nullptr);
    // A game update put a new file there (V8): it becomes the original, the
    // previous one is released.
    bool replace(const QString &gameKey, const QString &gameFolder, const QString &relativePath,
                 QString *error = nullptr);
    // True when the file now at `relativePath` (its size and modification
    // time) is neither what SSU last wrote nor the original SSU put back: a
    // game update or another tool changed it (V8). Missing files count as size -1.
    bool changedByOthers(const QString &gameKey, const QString &relativePath, qint64 size, qint64 modified) const;

    // Records what SSU wrote in the game, or (empty sha) that the original is back.
    void setInstalled(const QString &gameKey, const QString &relativePath, const QString &sha256, qint64 size,
                      qint64 modified);

    // The kept file still matches its checksum.
    bool check(const KeptOriginal &original, QString *error = nullptr) const;

    // Forgets a game's originals and deletes kept files no game uses (V9).
    void release(const QString &gameKey);
    // Moves a game's originals to another key (spec 04 W10: a key saved with
    // a document-portal path). Does nothing if `to` already has originals.
    void renameGame(const QString &from, const QString &to);

private:
    QString indexPath() const;
    bool saveLocked() const;
    // Puts `source` into the store; returns its checksum, or empty and why not.
    QString store(const QString &source, QString *error);
    KeptOriginal *findLocked(const QString &gameKey, const QString &relativePath);
    void collectGarbageLocked();

    QString m_root;
    bool m_hardLinks;
    mutable QMutex m_mutex;
    QHash<QString, QList<KeptOriginal>> m_games; // game key -> originals
};

// SHA-256 of a file's contents (hex), empty if it can't be read.
QString fileSha256(const QString &path);

// Whether a relative path stays inside the folder it is relative to.
bool isSafeRelativePath(const QString &relativePath);

} // namespace ssu
