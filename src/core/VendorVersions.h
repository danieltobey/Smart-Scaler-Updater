#pragma once

#include "Authenticode.h"
#include "LibrarySources.h"
#include "LibraryStore.h"
#include "Version.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QSet>
#include <QString>
#include <optional>

namespace ssu {

// One release of a library in its vendor's repository (spec 06 V2): the
// oldest commit holding that version of the file.
struct VendorRelease {
    QString name; // catalogue name, lower case
    Version version;
    QDateTime date; // the commit's date
    QString repository;
    QString commit;
    QString path; // in the repository
    qint64 size = 0;
};

// Every released version of the libraries in the vendors' repositories, for
// the game panel's version selectors (spec 06 V2, design notes). Found with
// one GitHub API request per series folder (the commits that changed it) and,
// for each commit not seen before, a few ranged downloads reading only the
// file's headers and version resource, which don't count against the API's
// limit. Everything is cached in a JSON file: released files never change, so
// a later refresh costs one conditional request per folder.
// Thread-safe: vendors are refreshed in parallel.
class VendorVersions {
public:
    explicit VendorVersions(QString path = defaultPath(), QList<VendorSource> sources = officialSources());

    // Default location: "vendor-versions.json" in SSU's data folder.
    static QString defaultPath();

    bool load();
    bool save() const;

    struct Summary {
        int requests = 0;    // API requests
        int rangedReads = 0; // partial downloads
        int unreachable = 0; // series that couldn't be listed
    };
    // Lists the releases of the series holding any of `names` (every series
    // when empty). Blocks; run it on its own thread. A failure keeps what was
    // cached and is logged as a warning (spec 05 S9).
    Summary refresh(const LibraryDownloader::HttpFactory &http, const QSet<QString> &names = {});

    // Releases of a catalogue name, newest first.
    QList<VendorRelease> versions(const QString &name) const;
    // Those at or above `floor`, the game's launch version (spec 06 Q7).
    QList<VendorRelease> versionsFrom(const QString &name, const Version &floor) const;
    std::optional<VendorRelease> find(const QString &name, const Version &version) const;
    // The release of `name` that shipped alongside `lead`: the newest one in
    // the same repository at or before the lead's commit (paired files, V1).
    std::optional<VendorRelease> releaseAlongside(const QString &name, const VendorRelease &lead) const;

private:
    struct Commit {
        QString sha;
        QDateTime date;
    };
    struct SeriesState {
        QByteArray etag;
        QList<Commit> commits; // newest first, as GitHub lists them
    };
    struct FileState {
        bool absent = false; // the file isn't in the folder at that commit
        std::optional<Version> version;
        qint64 size = 0;
    };
    friend class SeriesRefresh;

    QString m_path;
    QList<VendorSource> m_sources;
    mutable QMutex m_mutex;
    QHash<QString, SeriesState> m_series; // "<repository>|<folder>"
    QHash<QString, FileState> m_files;    // "<repository>|<path>|<commit>"
};

// What fetchRelease() did.
struct FetchResult {
    QList<StoredLibrary> added; // every file of the release now in the store, including ones already there
    QString error;              // why nothing was added
    int requests = 0;           // API requests
};

// Downloads a chosen release into the library store (spec 06 V3): the file at
// that commit, or for a set series (FSR SDK 2.x) every member at that commit,
// all or nothing. Each file passes spec 05's checks (listed size and
// checksum, vendor signature, version, not a development build) before it is
// kept. Blocks.
FetchResult fetchRelease(const VendorRelease &release, LibraryStore &store, const AuthenticodeVerifier &verifier,
                         Http &http, const QList<VendorSource> &sources = officialSources(),
                         const LibraryDownloader::Progress &progress = {});

} // namespace ssu
