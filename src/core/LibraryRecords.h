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
    qsizetype size() const { return m_records.size(); }

private:
    QString m_path;
    QHash<QString, LibraryRecord> m_records;
};

} // namespace ssu
