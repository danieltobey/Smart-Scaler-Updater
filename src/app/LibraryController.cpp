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

void LibraryController::start(const QList<ScannedGame> &games, const QHash<QString, QSet<Version>> &inUse,
                              const GpuVendors &gpus)
{
    if (m_thread)
        return;
    const QHash<QString, Version> needed = oldestInGames(games, gpus);
    // The libraries with a version selector in some game (spec 06 V1).
    QSet<QString> names;
    for (const ScannedGame &g : games) {
        for (const LibraryFile &f : g.libraries.files) {
            if (f.entry && !f.entry->selector.isEmpty())
                names.insert(f.entry->name);
        }
    }
    m_thread = QThread::create([this, needed, inUse, names] {
        LibraryStore store(m_root);
        store.load();
        const AuthenticodeVerifier verifier;
        LibraryDownloader downloader(store, verifier, m_http);
        m_result = downloader.run(needed, inUse, [this](qint64 received, qint64 total) {
            Q_EMIT progress(received, total); // queued to the GUI thread
        });
        if (m_result.downloaded.isEmpty() && m_result.failedChecks == 0 && m_result.unreachable == 0)
            qCInfo(lcLibraries).noquote() << "No newer libraries for your games";
        if (m_versions && !names.isEmpty()) {
            Q_EMIT listingVersions();
            m_versions->refresh(m_http, names);
        }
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

QString downloadProgressText(const QString &what, qint64 received, qint64 total)
{
    if (total <= 0)
        return u"Downloading %1…"_s.arg(what);
    received = std::clamp<qint64>(received, 0, total);
    constexpr qint64 MB = 1000 * 1000;
    const int percent = int(received * 100 / total);
    if (total < 10 * MB)
        return u"Downloading %1… %2%"_s.arg(what).arg(percent);
    const qint64 shown = received == total ? (total + MB / 2) / MB : received / MB;
    return u"Downloading %1… %2% (%3 of %4 MB)"_s.arg(what).arg(percent).arg(shown).arg((total + MB / 2) / MB);
}

bool ProgressThrottle::due(qint64 received, qint64 total)
{
    if (total > 0 && received >= total)
        return true; // the finished report
    if (m_shown.isValid() && m_shown.elapsed() < 1000)
        return false;
    m_shown.start();
    return true;
}

QString listingVersionsText()
{
    return u"Listing available versions…"_s;
}

} // namespace ssu
