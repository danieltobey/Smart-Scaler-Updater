#pragma once

#include "Catalogue.h"
#include "Discovery.h"
#include "LibraryRecords.h"
#include "Scan.h"

#include <QObject>
#include <QPointer>
#include <QThread>

namespace ssu {

// Runs the Scan for games task off the GUI thread (spec 04 W5): discovery,
// then the library scan, then saves the result as the last scan (W4). Only
// one scan runs at a time. Starting one is the user's permission for it
// (spec 01 item 13): nothing is read before start().
class ScanController : public QObject {
    Q_OBJECT
public:
    ScanController(const Catalogue &catalogue, QString libraryStorePath, QString lastScanPath,
                   QObject *parent = nullptr);
    ~ScanController() override;

    // Does nothing if a scan is already running.
    void start(const DiscoveryOptions &options);
    bool isRunning() const { return m_thread != nullptr; }
    int scansStarted() const { return m_started; }

Q_SIGNALS:
    void started();
    void finished(const ssu::LastScan &result);

private:
    const Catalogue &m_catalogue;
    QString m_lastScanPath;
    LibraryRecords m_store; // used only by the scan thread, one scan at a time
    bool m_storeLoaded = false;
    QPointer<QThread> m_thread;
    LastScan m_result;
    int m_started = 0;
};

} // namespace ssu
