#pragma once

#include "Authenticode.h"
#include "LibrarySources.h"
#include "LibraryStore.h"
#include "Scan.h"
#include "VendorVersions.h"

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
    // release lists of the libraries the games have (spec 06 V2). Does
    // nothing if already running.
    void start(const QList<ScannedGame> &games, const QHash<QString, QSet<Version>> &inUse = {});
    // The release lists to refresh during the task; none if unset.
    void setVendorVersions(VendorVersions *versions) { m_versions = versions; }
    bool isRunning() const { return m_thread != nullptr; }

    // The newest stored version of each library, read from the store's index.
    QHash<QString, Version> newestStored() const;

Q_SIGNALS:
    void started();
    void progress(qint64 received, qint64 total);
    void finished(const ssu::DownloadSummary &summary);

private:
    QString m_root;
    HttpFactory m_http;
    QPointer<QThread> m_thread;
    VendorVersions *m_versions = nullptr;
    DownloadSummary m_result;
};

} // namespace ssu
