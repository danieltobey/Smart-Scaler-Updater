#pragma once

#include "Version.h"

#include <QHash>
#include <QString>
#include <optional>

namespace ssu {

// What SSU last saw of one library file (spec 03 L7).
struct LibraryRecord {
    qint64 size = 0;
    qint64 modified = 0; // ms since the epoch
    std::optional<Version> version;
    std::optional<Version> original;
    QString originalSource;
    bool installedBySsu = false; // set by the upgrade spec once SSU replaces a file
    bool developmentBuild = false; // spec 07 U7, read with the version
    // Not known yet: saved before spec 07, or the file was put back by SSU.
    // The next scan reads it even if the file is unchanged.
    bool developmentBuildUnread = false;
};

// Saved library records, keyed by the file's full path. Only library data is
// kept here; a game's install state is never saved (spec 02 item 8).
class LibraryRecords {
public:
    explicit LibraryRecords(QString path = {}) : m_path(std::move(path)) {}

    // Default location: SSU's data folder.
    static QString defaultPath();

    bool load();
    bool save() const;

    const LibraryRecord *find(const QString &file) const;
    // Replaces every record under gameFolder with `records`.
    void replaceGame(const QString &gameFolder, const QHash<QString, LibraryRecord> &records);
    // Records a file SSU just wrote (spec 06 V7), so the next scan doesn't
    // take SSU's own change, even to an older version, for a game update.
    void recordWrite(const QString &file, qint64 size, qint64 modified, const std::optional<Version> &version,
                     bool installedBySsu);
    qsizetype size() const { return m_records.size(); }

private:
    QString m_path;
    QHash<QString, LibraryRecord> m_records;
};

} // namespace ssu
