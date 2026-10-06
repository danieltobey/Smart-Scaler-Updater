#pragma once

#include "Version.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QSet>
#include <QString>
#include <QStringList>
#include <optional>

namespace ssu {

// A file in a vendor repository's listing for one tag: its git checksum and size.
struct ListedFile {
    QString path; // in the repository: "lib/Windows_x86_64/rel/nvngx_dlss.dll"
    QString sha;  // git blob checksum (SHA-1 of "blob <size>\0" + contents)
    qint64 size = 0;
};

// One verified library file kept in the store (spec 05 S5).
struct StoredLibrary {
    QString name; // catalogue name, lower case
    Version version;
    QString sha;
    qint64 size = 0;
    QString repository; // "NVIDIA/DLSS"
    QString tag;
    bool inSet = false; // part of a set fetched together from `tag` (S8, item 9)
    QDateTime added;
};

// What SSU remembers of one vendor repository between passes.
struct RepositoryState {
    QByteArray tagsEtag; // for a conditional request: unchanged tags cost no request
    QStringList tags;
    // "<tag>/<folder>" -> file name -> listed file
    QHash<QString, QHash<QString, ListedFile>> listings;
};

// SSU's library store (spec 05 S5): verified library files under
// <root>/<name>/<version>/<name>, with an index of what is stored, the
// version of every checksum seen, and each repository's tags and listings.
// Files enter only through add(), after they passed every check, by a rename
// within the same folder tree, so the store never holds half a file.
// Thread-safe: vendors are fetched in parallel.
class LibraryStore {
public:
    explicit LibraryStore(QString root);

    // Default location: "libraries" in SSU's data folder.
    static QString defaultRoot();
    QString root() const { return m_root; }
    // Where downloads are written until they pass (same file system as the store).
    QString incomingFolder() const;

    bool load();
    bool save() const;

    QList<StoredLibrary> entries() const;
    std::optional<StoredLibrary> newest(const QString &name) const;
    std::optional<StoredLibrary> find(const QString &name, const QString &sha) const;
    QString filePath(const StoredLibrary &entry) const;

    // The version of a file with this checksum, if one has been read (item 2).
    std::optional<Version> knownVersion(const QString &sha) const;
    void rememberVersion(const QString &sha, const Version &version);

    RepositoryState repository(const QString &name) const;
    void setRepository(const QString &name, const RepositoryState &state);

    // Moves the verified file at `verifiedFile` into the store and records it.
    bool add(const StoredLibrary &entry, const QString &verifiedFile, QString *error = nullptr);

    // Removes every version that is neither the newest of its name nor in
    // `inUse` (name -> versions installed by SSU or pinned) (item 8).
    // Returns the entries removed.
    QList<StoredLibrary> prune(const QHash<QString, QSet<Version>> &inUse);

private:
    QString indexPath() const;
    bool saveLocked() const;

    QString m_root;
    mutable QMutex m_mutex;
    QList<StoredLibrary> m_entries;
    QHash<QString, Version> m_versions;
    QHash<QString, RepositoryState> m_repositories;
};

} // namespace ssu
