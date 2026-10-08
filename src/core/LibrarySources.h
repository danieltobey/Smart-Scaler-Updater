#pragma once

#include "Authenticode.h"
#include "Catalogue.h"
#include "LibraryStore.h"
#include "Gpus.h"
#include "Version.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <functional>
#include <memory>

class QIODevice;

namespace ssu {

struct ScannedGame;

// Files fetched from one folder of a repository, at the newest tag whose name
// matches `tagPattern` (spec 05 S1, S8).
struct SourceSeries {
    QString tagPattern; // regular expression; its first three captures number the tag
    QString folder;     // "lib/Windows_x86_64/rel"
    QStringList names;  // catalogue names, lower case
    bool asSet = false; // fetched together from one tag (FSR SDK 2.x, item 9)
};

// One vendor's official repository.
struct VendorSource {
    QString brand;      // catalogue brand: "DLSS"
    QString vendor;     // for messages: "NVIDIA"
    QString repository; // "NVIDIA/DLSS"
    QString signer;     // the signing certificate's organisation (S4.2)
    bool rejectDevelopmentBuilds = false; // S4.4
    QList<SourceSeries> series;
};

// NVIDIA's, AMD's and Intel's SDK repositories (S1).
const QList<VendorSource> &officialSources();

// The blocking HTTP calls a pass needs, run on the pass's own thread. Tests
// replace it with recorded responses.
struct HttpReply {
    int status = 0;     // 0 when no response arrived
    QByteArray body;    // for get()
    QByteArray etag;
    QString error;      // network error, when status is 0
    bool rateLimited = false;
    qint64 totalSize = -1; // for getRange(): the whole file's size, when known
};
class Http {
public:
    virtual ~Http() = default;
    // A GitHub API call; with an ETag, a 304 reply means unchanged.
    virtual HttpReply get(const QUrl &url, const QByteArray &etag = {}) = 0;
    // Writes the body to `out`, reporting each block received.
    virtual HttpReply download(const QUrl &url, QIODevice *out, const std::function<void(qint64)> &received) = 0;
    // Part of a file: `length` bytes from `from` (HTTP 206, or 200 with the
    // whole file from a server that ignores ranges). Not a GitHub API call,
    // so it doesn't count against the API's limit (spec 06 design notes).
    virtual HttpReply getRange(const QUrl &url, qint64 from, qint64 length);
};
// Over the network: HTTPS only, gives up after 30 s without data (S9).
std::unique_ptr<Http> makeNetworkHttp();

// Addresses of GitHub's API and of a file in a repository at a tag or commit.
QUrl githubApiUrl(const QString &repository, const QString &path,
                  const QList<std::pair<QString, QString>> &query = {});
QUrl githubRawUrl(const QString &repository, const QString &ref, const QString &path);
// A library's name for messages: "DLSS frame generation 310.9.1".
QString describeLibrary(const QString &name, const std::optional<Version> &version);

// The checks a downloaded file must pass before it is kept (S4, items 4-6).
// Returns the file's version, or nothing and why.
struct DownloadCheck {
    std::optional<Version> version;
    QString error;
};
DownloadCheck checkDownload(QByteArrayView data, const ListedFile &listed, const VendorSource &source,
                            const AuthenticodeVerifier &verifier);
// Git's checksum of a file's contents, as GitHub lists it.
QString gitBlobSha(QByteArrayView data);

// The oldest version of each upgradable library in the scanned games: what a
// newer download would improve on (S3, item 3). Files of unknown version don't count.
// Spec 07: a development build counts as older than the release of its own
// version (U7), and DLSS's files are left out when `gpus` can't use DLSS (U5).
QHash<QString, Version> oldestInGames(const QList<ScannedGame> &games, const GpuVendors &gpus = {});

// What a pass did, for the status line and tests.
struct DownloadSummary {
    QStringList downloaded;   // "DLSS 310.9.1"
    int failedChecks = 0;     // files rejected by S4
    int unreachable = 0;      // vendors that couldn't be reached
    int requests = 0;         // API requests made
};

// The Download newer libraries task (S6): fetches, for each vendor in
// parallel, the newest version of every library a game has in an older
// version, checks it and adds it to the store, then prunes the store.
// Blocks; run it on its own thread. Nothing is fetched for a vendor none of
// whose libraries the games need.
class LibraryDownloader {
public:
    using HttpFactory = std::function<std::unique_ptr<Http>()>;
    using Progress = std::function<void(qint64 received, qint64 total)>;

    LibraryDownloader(LibraryStore &store, const AuthenticodeVerifier &verifier, HttpFactory http,
                      QList<VendorSource> sources = officialSources());

    DownloadSummary run(const QHash<QString, Version> &needed, const QHash<QString, QSet<Version>> &inUse,
                        const Progress &progress = {});

private:
    LibraryStore &m_store;
    const AuthenticodeVerifier &m_verifier;
    HttpFactory m_http;
    QList<VendorSource> m_sources;
};

} // namespace ssu
