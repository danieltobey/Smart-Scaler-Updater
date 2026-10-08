#include "LibrarySources.h"
#include "Log.h"
#include "PeVersion.h"
#include "Scan.h"

#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QUrlQuery>

#include <atomic>
#include <thread>

using namespace Qt::StringLiterals;

namespace ssu {

const QList<VendorSource> &officialSources()
{
    static const QList<VendorSource> sources{
        {u"DLSS"_s, u"NVIDIA"_s, u"NVIDIA/DLSS"_s, u"NVIDIA Corporation"_s, true,
         {{uR"(^v(\d+)\.(\d+)\.(\d+)$)"_s, u"lib/Windows_x86_64/rel"_s,
           {u"nvngx_dlss.dll"_s, u"nvngx_dlssg.dll"_s, u"nvngx_dlssd.dll"_s}}}},
        {u"FSR"_s, u"AMD"_s, u"GPUOpen-LibrariesAndSDKs/FidelityFX-SDK"_s, u"Advanced Micro Devices"_s, false,
         {{uR"(^v(2)\.(\d+)\.(\d+)$)"_s, u"Kits/FidelityFX/signedbin"_s,
           {u"amd_fidelityfx_loader_dx12.dll"_s, u"amd_fidelityfx_upscaler_dx12.dll"_s,
            u"amd_fidelityfx_framegeneration_dx12.dll"_s},
           true},
          {uR"(^v(1)\.(1)\.(\d+)$)"_s, u"PrebuiltSignedDLL"_s,
           {u"amd_fidelityfx_dx12.dll"_s, u"amd_fidelityfx_vk.dll"_s}}}},
        {u"XeSS"_s, u"Intel"_s, u"intel/xess"_s, u"Intel Corporation"_s, false,
         {{uR"(^v(\d+)\.(\d+)\.(\d+)$)"_s, u"bin"_s,
           {u"libxess.dll"_s, u"libxess_dx11.dll"_s, u"libxess_fg.dll"_s, u"libxell.dll"_s}}}},
    };
    return sources;
}

// ---- Network ----

namespace {

class NetworkHttp : public Http {
public:
    HttpReply get(const QUrl &url, const QByteArray &etag) override
    {
        QNetworkRequest request = makeRequest(url);
        request.setRawHeader("Accept", "application/vnd.github+json");
        request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
        if (!etag.isEmpty())
            request.setRawHeader("If-None-Match", etag);
        return run(request, nullptr, {});
    }

    HttpReply download(const QUrl &url, QIODevice *out, const std::function<void(qint64)> &received) override
    {
        return run(makeRequest(url), out, received);
    }

    HttpReply getRange(const QUrl &url, qint64 from, qint64 length) override
    {
        QNetworkRequest request = makeRequest(url);
        request.setRawHeader("Range", "bytes=" + QByteArray::number(from) + '-' + QByteArray::number(from + length - 1));
        HttpReply reply = run(request, nullptr, {});
        if (reply.status == 206) {
            // "bytes 0-65535/54779504"
            const qsizetype slash = m_contentRange.lastIndexOf('/');
            bool ok = false;
            const qint64 total = slash >= 0 ? m_contentRange.mid(slash + 1).toLongLong(&ok) : -1;
            reply.totalSize = ok ? total : -1;
        } else if (reply.status == 200) {
            reply.totalSize = reply.body.size();
            reply.body = reply.body.mid(from, length);
            reply.status = 206;
        }
        return reply;
    }

private:
    static QNetworkRequest makeRequest(const QUrl &url)
    {
        QNetworkRequest request(url);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        request.setHeader(QNetworkRequest::UserAgentHeader, u"SmartScalerUpdater/0.1"_s);
        request.setTransferTimeout(std::chrono::seconds(30)); // S9: 30 s without data
        return request;
    }

    HttpReply run(const QNetworkRequest &request, QIODevice *out, const std::function<void(qint64)> &received)
    {
        HttpReply result;
        if (request.url().scheme() != "https"_L1) {
            result.error = u"not an HTTPS address"_s;
            return result;
        }
        QNetworkReply *reply = m_nam.get(request);
        QEventLoop loop;
        bool writeFailed = false;
        QObject::connect(reply, &QNetworkReply::readyRead, &loop, [&] {
            const QByteArray block = reply->readAll();
            if (!out) {
                result.body += block;
                return;
            }
            if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
                return; // an error page isn't the file (ranged reads have no `out`)
            if (out->write(block) != block.size()) {
                writeFailed = true;
                reply->abort();
                return;
            }
            if (received)
                received(block.size());
        });
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();
        result.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.etag = reply->rawHeader("ETag");
        m_contentRange = reply->rawHeader("Content-Range");
        result.rateLimited = (result.status == 403 || result.status == 429)
                             && reply->rawHeader("x-ratelimit-remaining") == "0";
        if (writeFailed)
            result.error = u"can't write the download: %1"_s.arg(out->errorString());
        else if (reply->error() != QNetworkReply::NoError && result.status == 0)
            result.error = reply->errorString();
        else if (reply->error() != QNetworkReply::NoError && result.status < 400)
            result.error = reply->errorString(); // cut off mid-transfer
        reply->deleteLater();
        return result;
    }

    QNetworkAccessManager m_nam;
    QByteArray m_contentRange; // of the last reply
};

} // namespace

HttpReply Http::getRange(const QUrl &, qint64, qint64)
{
    HttpReply reply;
    reply.error = u"ranged requests aren't supported here"_s;
    return reply;
}

std::unique_ptr<Http> makeNetworkHttp()
{
    return std::make_unique<NetworkHttp>();
}

// ---- Checks ----

QString gitBlobSha(QByteArrayView data)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData("blob " + QByteArray::number(data.size()) + '\0');
    hash.addData(data);
    return QString::fromLatin1(hash.result().toHex());
}

DownloadCheck checkDownload(QByteArrayView data, const ListedFile &listed, const VendorSource &source,
                            const AuthenticodeVerifier &verifier)
{
    DownloadCheck result;
    // 1. Intact: as listed in the repository.
    if (data.size() != listed.size) {
        result.error = u"its size (%1 bytes) isn't the listed size (%2 bytes)"_s.arg(data.size()).arg(listed.size);
        return result;
    }
    if (gitBlobSha(data) != listed.sha) {
        result.error = u"its checksum isn't the listed one"_s;
        return result;
    }
    // 2. Authentic: signed by the brand's vendor.
    const SignatureCheck signature = verifier.check(data);
    if (!signature.valid) {
        result.error = u"its signature isn't valid (%1)"_s.arg(signature.error);
        return result;
    }
    if (signature.signer != source.signer) {
        result.error = u"it is signed by %1, not %2"_s.arg(signature.signer, source.signer);
        return result;
    }
    // 3. Right file: a version can be read.
    const PeVersionResult version = readPeVersion(data);
    if (!version.version) {
        result.error = u"its version can't be read (%1)"_s.arg(version.error);
        return result;
    }
    // 4. Not a development build: those show a watermark in game.
    if (source.rejectDevelopmentBuilds && isDevelopmentBuild(data)) {
        result.error = u"it is a development build"_s;
        return result;
    }
    result.version = version.version;
    return result;
}

namespace {

// The version just below `v` (310.9.1.0 -> 310.9.0.65535), or nothing for 0.0.0.0.
std::optional<Version> justBelow(Version v)
{
    for (auto part = v.parts.rbegin(); part != v.parts.rend(); ++part) {
        if (*part > 0) {
            --*part;
            std::fill(v.parts.rbegin(), part, quint16(0xFFFF));
            return v;
        }
    }
    return std::nullopt;
}

} // namespace

QHash<QString, Version> oldestInGames(const QList<ScannedGame> &games, const GpuVendors &gpus)
{
    QHash<QString, Version> oldest;
    for (const ScannedGame &game : games) {
        for (const LibraryFile &file : game.libraries.files) {
            if (!file.entry || file.entry->role != LibraryRole::Upgradable || !file.version)
                continue;
            // Spec 07 U5: no DLSS for a machine that can't run it.
            if (file.entry->brand == "DLSS"_L1 && !gpus.canUseDlss())
                continue;
            // Spec 07 U7: a development build is older than the release of its
            // own version, so the pass fetches that release ("newer than needed").
            std::optional<Version> version = file.version;
            if (file.developmentBuild)
                version = justBelow(*file.version);
            if (!version)
                continue;
            auto it = oldest.find(file.entry->name);
            if (it == oldest.end())
                oldest.insert(file.entry->name, *version);
            else if (*version < *it)
                *it = *version;
        }
    }
    return oldest;
}

// ---- The pass ----

namespace {

QUrl apiUrl(const QString &repository, const QString &path, const QList<std::pair<QString, QString>> &query = {})
{
    return githubApiUrl(repository, path, query);
}

QUrl rawUrl(const QString &repository, const QString &tag, const QString &path)
{
    return githubRawUrl(repository, tag, path);
}

QString describe(const QString &name, const std::optional<Version> &version)
{
    return describeLibrary(name, version);
}

} // namespace

QUrl githubApiUrl(const QString &repository, const QString &path, const QList<std::pair<QString, QString>> &query)
{
    QUrl url(u"https://api.github.com/repos/%1/%2"_s.arg(repository, path));
    QUrlQuery q;
    for (const auto &[key, value] : query)
        q.addQueryItem(key, value);
    url.setQuery(q);
    return url;
}

QUrl githubRawUrl(const QString &repository, const QString &ref, const QString &path)
{
    QUrl url;
    url.setScheme(u"https"_s);
    url.setHost(u"raw.githubusercontent.com"_s);
    url.setPath(u"/%1/%2/%3"_s.arg(repository, ref, path));
    return url;
}

QString describeLibrary(const QString &name, const std::optional<Version> &version)
{
    const CatalogueEntry *entry = Catalogue::builtIn().match(name);
    QString text = entry ? u"%1 %2"_s.arg(entry->brand, entry->feature) : name;
    if (version)
        text += u' ' + (entry ? entry->shortVersion(*version) : version->toString());
    return text;
}

namespace {

struct SharedProgress {
    std::atomic<qint64> received = 0;
    std::atomic<qint64> total = 0;
    QMutex mutex; // serialises calls to the callback
    LibraryDownloader::Progress callback;
    qint64 reported = -1;

    void report(bool force = false)
    {
        if (!callback)
            return;
        QMutexLocker lock(&mutex);
        const qint64 now = received;
        if (!force && reported >= 0 && now - reported < 1024 * 1024)
            return;
        reported = now;
        callback(now, total);
    }
};

class VendorPass {
public:
    VendorPass(const VendorSource &source, LibraryStore &store, const AuthenticodeVerifier &verifier, Http &http,
               const QHash<QString, Version> &needed, SharedProgress &progress)
        : m_source(source), m_store(store), m_verifier(verifier), m_http(http), m_needed(needed), m_progress(progress)
    {
    }

    DownloadSummary run()
    {
        QList<const SourceSeries *> series;
        for (const SourceSeries &s : m_source.series) {
            if (std::ranges::any_of(s.names, [&](const QString &n) { return m_needed.contains(n); }))
                series.append(&s);
        }
        if (series.isEmpty())
            return m_summary; // no game needs this vendor's libraries: nothing is fetched

        m_state = m_store.repository(m_source.repository);
        if (!fetchTags())
            return m_summary;

        // Plan every download first, so the progress total is known.
        struct Plan {
            const SourceSeries *series;
            QString tag;
            QList<std::pair<QString, ListedFile>> files;
        };
        QList<Plan> plans;
        for (const SourceSeries *s : series) {
            const QString tag = newestTag(*s);
            if (tag.isEmpty()) {
                qCWarning(lcLibraries).noquote() << u"No release of %1's libraries found in %2"_s.arg(m_source.vendor,
                                                                                                       m_source.repository);
                continue;
            }
            const auto listing = fetchListing(tag, s->folder);
            if (!listing)
                continue;
            Plan plan{s, tag, {}};
            for (const QString &name : s->names) {
                const auto listed = listing->constFind(name);
                if (listed == listing->cend() || !wanted(name, *listed))
                    continue;
                plan.files.append({name, *listed});
            }
            if (s->asSet && !plan.files.isEmpty()) {
                // The whole set, from this one tag, or nothing (item 9).
                plan.files.clear();
                for (const QString &name : s->names) {
                    const auto listed = listing->constFind(name);
                    if (listed != listing->cend() && !m_store.find(name, listed->sha))
                        plan.files.append({name, *listed});
                }
            }
            for (const auto &[name, listed] : std::as_const(plan.files))
                m_progress.total += listed.size;
            if (!plan.files.isEmpty())
                plans.append(plan);
        }
        m_store.setRepository(m_source.repository, m_state);
        m_store.save();
        m_progress.report(true);

        for (const Plan &plan : std::as_const(plans))
            fetchPlan(*plan.series, plan.tag, plan.files);
        return m_summary;
    }

private:
    void unreachable(const HttpReply &reply, const QString &what)
    {
        ++m_summary.unreachable;
        if (reply.rateLimited) {
            qCWarning(lcLibraries).noquote()
                << u"GitHub's limit on requests was reached while asking %1 for %2; will retry at the next pass"_s
                       .arg(m_source.vendor, what);
        } else {
            const QString why = reply.status ? u"HTTP %1"_s.arg(reply.status) : reply.error;
            qCWarning(lcLibraries).noquote()
                << u"Can't reach %1's repository for %2 (%3); will retry at the next pass"_s.arg(m_source.vendor, what, why);
        }
    }

    bool fetchTags()
    {
        ++m_summary.requests;
        const HttpReply reply = m_http.get(apiUrl(m_source.repository, u"tags"_s, {{u"per_page"_s, u"100"_s}}),
                                           m_state.tags.isEmpty() ? QByteArray() : m_state.tagsEtag);
        if (reply.status == 304)
            return true;
        if (reply.status != 200 || !reply.error.isEmpty()) {
            unreachable(reply, u"its releases"_s);
            return false;
        }
        QStringList tags;
        for (const QJsonValue &v : QJsonDocument::fromJson(reply.body).array())
            tags.append(v.toObject().value("name"_L1).toString());
        m_state.tags = tags;
        m_state.tagsEtag = reply.etag;
        return true;
    }

    // Tags are only where to look (S2); the newest is found by its numbers.
    QString newestTag(const SourceSeries &series) const
    {
        const QRegularExpression pattern(series.tagPattern);
        QString best;
        Version bestVersion;
        for (const QString &tag : m_state.tags) {
            const QRegularExpressionMatch m = pattern.match(tag);
            if (!m.hasMatch())
                continue;
            Version v;
            for (int i = 0; i < 3; ++i)
                v.parts[size_t(i)] = quint16(m.captured(i + 1).toUInt());
            if (best.isEmpty() || v > bestVersion) {
                best = tag;
                bestVersion = v;
            }
        }
        return best;
    }

    std::optional<QHash<QString, ListedFile>> fetchListing(const QString &tag, const QString &folder)
    {
        const QString key = tag + u'/' + folder;
        if (const auto it = m_state.listings.constFind(key); it != m_state.listings.cend())
            return *it; // a tag's files never change
        ++m_summary.requests;
        const HttpReply reply = m_http.get(apiUrl(m_source.repository, u"contents/"_s + folder, {{u"ref"_s, tag}}));
        if (reply.status != 200 || !reply.error.isEmpty()) {
            unreachable(reply, u"the files of %1"_s.arg(tag));
            return std::nullopt;
        }
        QHash<QString, ListedFile> files;
        for (const QJsonValue &v : QJsonDocument::fromJson(reply.body).array()) {
            const QJsonObject o = v.toObject();
            if (o.value("type"_L1).toString() != "file"_L1)
                continue;
            files.insert(o.value("name"_L1).toString().toLower(),
                         {o.value("path"_L1).toString(), o.value("sha"_L1).toString(), o.value("size"_L1).toInteger()});
        }
        // Only the newest tag of each folder is kept.
        m_state.listings.removeIf([&](const auto &it) { return it.key().endsWith(u'/' + folder); });
        m_state.listings.insert(key, files);
        return files;
    }

    // Whether this listed file could improve on a game's copy (S3).
    bool wanted(const QString &name, const ListedFile &listed) const
    {
        const auto needed = m_needed.constFind(name);
        if (needed == m_needed.cend() || m_store.find(name, listed.sha))
            return false;
        const auto known = m_store.knownVersion(listed.sha);
        return !known || *known > *needed; // unknown: download once to read it (item 2)
    }

    void fetchPlan(const SourceSeries &series, const QString &tag, const QList<std::pair<QString, ListedFile>> &files)
    {
        struct Checked {
            QString name;
            ListedFile listed;
            Version version;
            std::unique_ptr<QTemporaryFile> file;
        };
        std::vector<Checked> checked;
        for (const auto &[name, listed] : files) {
            auto file = download(tag, name, listed);
            if (!file) {
                if (series.asSet)
                    return; // an incomplete set is no use
                continue;
            }
            const auto version = check(*file, name, listed);
            if (!version) {
                if (series.asSet)
                    return;
                continue;
            }
            m_store.rememberVersion(listed.sha, *version);
            checked.push_back({name, listed, *version, std::move(file)});
        }
        m_store.save();

        auto improves = [&](const Checked &c) {
            const auto needed = m_needed.constFind(c.name);
            return needed != m_needed.cend() && c.version > *needed;
        };
        const bool setImproves = series.asSet && std::ranges::any_of(checked, improves);
        for (Checked &c : checked) {
            if (!(series.asSet ? setImproves : improves(c))) {
                qCDebug(lcLibraries).noquote() << describe(c.name, c.version) << "is no newer than the games' copies";
                continue;
            }
            StoredLibrary entry{c.name, c.version, c.listed.sha, c.listed.size, m_source.repository, tag,
                                series.asSet, QDateTime::currentDateTimeUtc()};
            c.file->close();
            QString error;
            if (!m_store.add(entry, c.file->fileName(), &error)) {
                qCCritical(lcLibraries).noquote()
                    << u"Can't keep %1: %2"_s.arg(describe(c.name, c.version), error);
                continue;
            }
            c.file->setAutoRemove(false); // it is the store's now
            qCInfo(lcLibraries).noquote() << u"%1 downloaded from %2"_s.arg(describe(c.name, c.version), m_source.vendor);
            m_summary.downloaded.append(describe(c.name, c.version));
        }
    }

    std::unique_ptr<QTemporaryFile> download(const QString &tag, const QString &name, const ListedFile &listed)
    {
        QDir().mkpath(m_store.incomingFolder());
        auto file = std::make_unique<QTemporaryFile>(m_store.incomingFolder() + u"/XXXXXX.part"_s);
        if (!file->open()) {
            qCCritical(lcLibraries).noquote() << u"Can't download %1: %2"_s.arg(describe(name, {}), file->errorString());
            return nullptr;
        }
        qint64 got = 0;
        const HttpReply reply = m_http.download(rawUrl(m_source.repository, tag, listed.path), file.get(), [&](qint64 n) {
            got += n;
            m_progress.received += n;
            m_progress.report();
        });
        if (reply.status != 200 || !reply.error.isEmpty()) {
            m_progress.received -= got; // it starts again at the next pass
            m_progress.total -= listed.size;
            unreachable(reply, describe(name, {}));
            return nullptr;
        }
        file->flush();
        return file;
    }

    std::optional<Version> check(QTemporaryFile &file, const QString &name, const ListedFile &listed)
    {
        const qint64 size = file.size();
        uchar *mapped = size > 0 ? file.map(0, size) : nullptr;
        const QByteArrayView data = mapped ? QByteArrayView(mapped, size) : QByteArrayView();
        const DownloadCheck result = checkDownload(data, listed, m_source, m_verifier);
        if (mapped)
            file.unmap(mapped);
        if (!result.version) {
            ++m_summary.failedChecks;
            qCCritical(lcLibraries).noquote()
                << u"%1 from %2 was rejected: %3. It was deleted; nothing else changed"_s.arg(describe(name, {}),
                                                                                              m_source.vendor, result.error);
        }
        return result.version;
    }

    const VendorSource &m_source;
    LibraryStore &m_store;
    const AuthenticodeVerifier &m_verifier;
    Http &m_http;
    const QHash<QString, Version> &m_needed;
    SharedProgress &m_progress;
    RepositoryState m_state;
    DownloadSummary m_summary;
};

} // namespace

LibraryDownloader::LibraryDownloader(LibraryStore &store, const AuthenticodeVerifier &verifier, HttpFactory http,
                                     QList<VendorSource> sources)
    : m_store(store), m_verifier(verifier), m_http(std::move(http)), m_sources(std::move(sources))
{
}

DownloadSummary LibraryDownloader::run(const QHash<QString, Version> &needed,
                                       const QHash<QString, QSet<Version>> &inUse, const Progress &progress)
{
    SharedProgress shared;
    shared.callback = progress;
    // Each vendor on its own thread with its own connection; one failing
    // doesn't stop the others (S9).
    std::vector<DownloadSummary> results(size_t(m_sources.size()));
    {
        std::vector<std::jthread> threads;
        for (qsizetype i = 0; i < m_sources.size(); ++i) {
            threads.emplace_back([&, i] {
                const std::unique_ptr<Http> http = m_http();
                VendorPass pass(m_sources.at(i), m_store, m_verifier, *http, needed, shared);
                results[size_t(i)] = pass.run();
            });
        }
    }
    DownloadSummary summary;
    for (const DownloadSummary &r : results) {
        summary.downloaded += r.downloaded;
        summary.failedChecks += r.failedChecks;
        summary.unreachable += r.unreachable;
        summary.requests += r.requests;
    }
    for (const StoredLibrary &e : m_store.prune(inUse))
        qCInfo(lcLibraries).noquote() << u"Removed %1 from the library store: a newer one replaced it"_s.arg(
            describe(e.name, e.version));
    QDir(m_store.incomingFolder()).removeRecursively(); // leftovers of an interrupted pass
    shared.report(true);
    return summary;
}

} // namespace ssu
