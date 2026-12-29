#pragma once

#include "Authenticode.h"
#include "LibrarySources.h"
#include "LibraryStore.h"
#include "Scan.h"
#include "VendorVersions.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QThread>

namespace ssu {

// Runs the Download newer libraries task off the GUI thread (spec 05 S6).
// Starting it is the user's permission to use the network (D13): nothing is
// fetched before start().
class LibraryController : public QObject {
    Q_OBJECT
public:
    using HttpFactory = LibraryDownloader::HttpFactory;

    // `http` defaults to the network; tests pass recorded responses.
    explicit LibraryController(QString storeRoot, HttpFactory http = {}, QObject *parent = nullptr);
    ~LibraryController() override;

    // Fetches what the scanned games need, keeping `inUse` (installed or
    // locked versions, spec 06 V10) when pruning, and refreshes the vendor
    // release lists of the libraries the games have (spec 06 V2). DLSS isn't
    // fetched when `gpus` can't use it (spec 07 U5). Does nothing if already running.
    void start(const QList<ScannedGame> &games, const QHash<QString, QSet<Version>> &inUse = {},
               const GpuVendors &gpus = {});
    // The release lists to refresh during the task; none if unset.
    void setVendorVersions(VendorVersions *versions) { m_versions = versions; }
    bool isRunning() const { return m_thread != nullptr; }

    // The newest stored version of each library, read from the store's index.
    QHash<QString, Version> newestStored() const;

Q_SIGNALS:
    void started();
    void progress(qint64 received, qint64 total);
    // The downloads are done; the vendor release lists are being refreshed (spec 05 S7).
    void listingVersions();
    void finished(const ssu::DownloadSummary &summary);

private:
    QString m_root;
    HttpFactory m_http;
    QPointer<QThread> m_thread;
    VendorVersions *m_versions = nullptr;
    DownloadSummary m_result;
};

// Status line text for a download (spec 05 S7): "Downloading libraries… 50% (115 of 230 MB)".
// Under 10 MB only the percentage shows.
QString downloadProgressText(const QString &what, qint64 received, qint64 total);

// Lets a download's progress through at most once a second, plus its first
// report and the finished one, so the status line doesn't flicker (spec 05 S7).
class ProgressThrottle {
public:
    bool due(qint64 received, qint64 total);

private:
    QElapsedTimer m_shown;
};

// While the vendor release lists are refreshed.
QString listingVersionsText();

} // namespace ssu
