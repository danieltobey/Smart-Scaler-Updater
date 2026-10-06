#include "LibraryController.h"
#include "Log.h"

using namespace Qt::StringLiterals;

namespace ssu {

LibraryController::LibraryController(QString storeRoot, HttpFactory http, QObject *parent)
    : QObject(parent), m_root(std::move(storeRoot)), m_http(http ? std::move(http) : HttpFactory(makeNetworkHttp))
{
}

LibraryController::~LibraryController()
{
    if (m_thread)
        m_thread->wait();
}

QHash<QString, Version> LibraryController::newestStored() const
{
    LibraryStore store(m_root);
    store.load();
    QHash<QString, Version> newest;
    for (const StoredLibrary &e : store.entries()) {
        auto it = newest.find(e.name);
        if (it == newest.end())
            newest.insert(e.name, e.version);
        else if (e.version > *it)
            *it = e.version;
    }
    return newest;
}

void LibraryController::start(const QList<ScannedGame> &games)
{
    if (m_thread)
        return;
    const QHash<QString, Version> needed = oldestInGames(games);
    // Versions SSU installed or the user pinned stay in the store; both come
    // with the upgrade spec, so nothing is in use yet.
    const QHash<QString, QSet<Version>> inUse;
    m_thread = QThread::create([this, needed, inUse] {
        LibraryStore store(m_root);
        store.load();
        const AuthenticodeVerifier verifier;
        LibraryDownloader downloader(store, verifier, m_http);
        m_result = downloader.run(needed, inUse, [this](qint64 received, qint64 total) {
            Q_EMIT progress(received, total); // queued to the GUI thread
        });
        if (m_result.downloaded.isEmpty() && m_result.failedChecks == 0 && m_result.unreachable == 0)
            qCInfo(lcLibraries).noquote() << "No newer libraries for your games";
    });
    m_thread->setObjectName(u"ssu-libraries"_s);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread = nullptr;
        Q_EMIT finished(std::exchange(m_result, {}));
    });
    Q_EMIT started();
    m_thread->start();
}

} // namespace ssu
