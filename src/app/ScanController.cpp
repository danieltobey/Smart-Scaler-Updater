#include "ScanController.h"
#include "Log.h"

using namespace Qt::StringLiterals;

namespace ssu {

ScanController::ScanController(const Catalogue &catalogue, QString libraryStorePath, QString lastScanPath,
                               QObject *parent)
    : QObject(parent), m_catalogue(catalogue), m_lastScanPath(std::move(lastScanPath)),
      m_store(std::move(libraryStorePath))
{
}

ScanController::~ScanController()
{
    if (m_thread)
        m_thread->wait();
}

LibraryRecords *ScanController::records()
{
    if (!m_storeLoaded && !m_thread)
        m_storeLoaded = m_store.load();
    return &m_store;
}

void ScanController::start(const DiscoveryOptions &options)
{
    if (m_thread)
        return;
    ++m_started;
    m_thread = QThread::create([this, options] {
        if (!m_storeLoaded)
            m_storeLoaded = m_store.load();
        Discovery discovery(options, m_catalogue);
        LastScan result;
        const QList<Game> games = discovery.scan();
        result.games = scanLibraries(games, m_catalogue, &m_store);
        if (m_afterScan)
            m_afterScan(result.games, m_store);
        result.time = QDateTime::currentDateTime();
        result.save(m_lastScanPath);
        m_result = std::move(result); // read on this object's thread once the scan thread ends
    });
    m_thread->setObjectName(u"ssu-scan"_s);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread = nullptr;
        Q_EMIT finished(std::exchange(m_result, {}));
    });
    Q_EMIT started();
    m_thread->start();
}

} // namespace ssu
