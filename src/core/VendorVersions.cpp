#include "VendorVersions.h"
#include "Log.h"
#include "PeVersion.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>

#include <algorithm>
#include <cstring>
#include <thread>
#include <vector>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

constexpr qint64 BlockSize = 64 * 1024;
constexpr int PerPage = 100;
constexpr int MaxPages = 10;

QString seriesKey(const QString &repository, const QString &folder)
{
    return repository + u'|' + folder;
}

QString fileKey(const QString &repository, const QString &path, const QString &commit)
{
    return repository + u'|' + path + u'|' + commit;
}

// Reads a remote file in 64 KB blocks with ranged requests, each block once.
class RangedFile {
public:
    RangedFile(Http &http, QUrl url) : m_http(http), m_url(std::move(url)) {}

    // Fetches the first block: the file's size, or why it can't be read.
    // `missing` is set when the file isn't there (HTTP 404).
    bool open(bool &missing)
    {
        missing = false;
        const QByteArray *first = block(0);
        if (!first) {
            missing = m_lastStatus == 404;
            return false;
        }
        return m_size >= 0;
    }

    bool read(qint64 offset, char *out, qint64 length)
    {
        while (length > 0) {
            const qint64 index = offset / BlockSize;
            const QByteArray *b = block(index);
            if (!b)
                return false;
            const qint64 within = offset - index * BlockSize;
            const qint64 n = std::min(length, qint64(b->size()) - within);
            if (n <= 0)
                return false;
            std::memcpy(out, b->constData() + within, size_t(n));
            out += n;
            offset += n;
            length -= n;
        }
        return true;
    }

    qint64 size() const { return m_size; }
    int requests() const { return m_requests; }
    const HttpReply &lastReply() const { return m_lastReply; }

private:
    const QByteArray *block(qint64 index)
    {
        if (const auto it = m_blocks.constFind(index); it != m_blocks.cend())
            return &*it;
        if (m_size >= 0 && index * BlockSize >= m_size)
            return nullptr;
        ++m_requests;
        m_lastReply = m_http.getRange(m_url, index * BlockSize, BlockSize);
        m_lastStatus = m_lastReply.status;
        if (m_lastReply.status != 206 || !m_lastReply.error.isEmpty())
            return nullptr;
        if (m_size < 0)
            m_size = m_lastReply.totalSize;
        return &*m_blocks.insert(index, m_lastReply.body);
    }

    Http &m_http;
    QUrl m_url;
    QHash<qint64, QByteArray> m_blocks;
    qint64 m_size = -1;
    int m_requests = 0;
    int m_lastStatus = 0;
    HttpReply m_lastReply;
};

} // namespace

// One series folder of one vendor: lists its commits, then reads the version
// of each wanted file at each commit not seen before.
class SeriesRefresh {
public:
    SeriesRefresh(VendorVersions &owner, const VendorSource &source, const SourceSeries &series, Http &http,
                  const QSet<QString> &names)
        : m_owner(owner), m_source(source), m_series(series), m_http(http), m_names(names)
    {
    }

    VendorVersions::Summary run()
    {
        const QString key = seriesKey(m_source.repository, m_series.folder);
        VendorVersions::SeriesState state;
        {
            QMutexLocker lock(&m_owner.m_mutex);
            state = m_owner.m_series.value(key);
        }
        if (!listCommits(state))
            return m_summary;
        {
            QMutexLocker lock(&m_owner.m_mutex);
            m_owner.m_series.insert(key, state);
        }
        for (const QString &name : m_series.names) {
            if (!m_names.isEmpty() && !m_names.contains(name))
                continue;
            for (const VendorVersions::Commit &commit : std::as_const(state.commits))
                readFile(name, commit);
        }
        return m_summary;
    }

private:
    void unreachable(const HttpReply &reply, const QString &what)
    {
        ++m_summary.unreachable;
        const QString why = reply.rateLimited ? u"GitHub's limit on requests was reached"_s
                            : reply.status    ? u"HTTP %1"_s.arg(reply.status)
                                              : reply.error;
        qCWarning(lcLibraries).noquote()
            << u"Can't list %1's releases of %2 (%3); the versions known so far are kept"_s.arg(m_source.vendor, what, why);
    }

    bool listCommits(VendorVersions::SeriesState &state)
    {
        QList<VendorVersions::Commit> commits;
        QByteArray etag;
        for (int page = 1; page <= MaxPages; ++page) {
            QList<std::pair<QString, QString>> query{{u"path"_s, m_series.folder}, {u"per_page"_s, QString::number(PerPage)}};
            if (page > 1)
                query.append({u"page"_s, QString::number(page)});
            ++m_summary.requests;
            const HttpReply reply = m_http.get(githubApiUrl(m_source.repository, u"commits"_s, query),
                                               page == 1 && !state.commits.isEmpty() ? state.etag : QByteArray());
            if (page == 1 && reply.status == 304)
                return true; // nothing new (GitHub doesn't count it)
            if (reply.status != 200 || !reply.error.isEmpty()) {
                unreachable(reply, m_series.folder);
                return false;
            }
            if (page == 1)
                etag = reply.etag;
            const QJsonArray list = QJsonDocument::fromJson(reply.body).array();
            for (const QJsonValue &v : list) {
                const QJsonObject o = v.toObject();
                const QString sha = o.value("sha"_L1).toString();
                const QDateTime date = QDateTime::fromString(
                    o.value("commit"_L1).toObject().value("committer"_L1).toObject().value("date"_L1).toString(),
                    Qt::ISODate);
                if (!sha.isEmpty())
                    commits.append({sha, date});
            }
            if (list.size() < PerPage)
                break;
        }
        state.etag = etag;
        state.commits = commits;
        return true;
    }

    void readFile(const QString &name, const VendorVersions::Commit &commit)
    {
        const QString path = m_series.folder + u'/' + name;
        const QString key = fileKey(m_source.repository, path, commit.sha);
        {
            QMutexLocker lock(&m_owner.m_mutex);
            if (m_owner.m_files.contains(key))
                return;
        }
        RangedFile file(m_http, githubRawUrl(m_source.repository, commit.sha, path));
        bool missing = false;
        VendorVersions::FileState state;
        if (file.open(missing)) {
            const PeRead read = [&](qint64 offset, char *out, qint64 length) { return file.read(offset, out, length); };
            const PeVersionResult result = readPeVersion(read, file.size());
            state.version = result.version;
            state.size = file.size();
            if (!result.version)
                qCWarning(lcLibraries).noquote() << u"Can't read the version of %1 at %2 in %3: %4"_s.arg(
                    describeLibrary(name, {}), commit.sha.left(10), m_source.repository, result.error);
        } else if (missing) {
            state.absent = true;
        } else {
            m_summary.rangedReads += file.requests();
            if (!m_warned) {
                m_warned = true;
                unreachable(file.lastReply(), describeLibrary(name, {}));
            }
            return; // not cached: retried at the next refresh
        }
        m_summary.rangedReads += file.requests();
        QMutexLocker lock(&m_owner.m_mutex);
        m_owner.m_files.insert(key, state);
    }

    VendorVersions &m_owner;
    const VendorSource &m_source;
    const SourceSeries &m_series;
    Http &m_http;
    const QSet<QString> &m_names;
    VendorVersions::Summary m_summary;
    bool m_warned = false;
};

VendorVersions::VendorVersions(QString path, QList<VendorSource> sources)
    : m_path(std::move(path)), m_sources(std::move(sources))
{
}

QString VendorVersions::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/vendor-versions.json"_s;
}

bool VendorVersions::load()
{
    QMutexLocker lock(&m_mutex);
    m_series.clear();
    m_files.clear();
    QFile file(m_path);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't open" << m_path << ":" << file.errorString();
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value("format"_L1).toInt() != 1) {
        qCWarning(lcLibraries).noquote() << "Ignoring unreadable" << m_path;
        return false;
    }
    const QJsonObject series = root.value("series"_L1).toObject();
    for (auto it = series.begin(); it != series.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        SeriesState state;
        state.etag = o.value("etag"_L1).toString().toUtf8();
        for (const QJsonValue &c : o.value("commits"_L1).toArray()) {
            const QJsonObject co = c.toObject();
            state.commits.append({co.value("sha"_L1).toString(),
                                  QDateTime::fromString(co.value("date"_L1).toString(), Qt::ISODate)});
        }
        m_series.insert(it.key(), state);
    }
    const QJsonObject files = root.value("files"_L1).toObject();
    for (auto it = files.begin(); it != files.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        FileState state;
        state.absent = o.value("absent"_L1).toBool();
        state.version = Version::fromString(o.value("version"_L1).toString());
        state.size = o.value("size"_L1).toInteger();
        m_files.insert(it.key(), state);
    }
    return true;
}

bool VendorVersions::save() const
{
    QMutexLocker lock(&m_mutex);
    QJsonObject series;
    for (auto it = m_series.begin(); it != m_series.end(); ++it) {
        QJsonArray commits;
        for (const Commit &c : it->commits)
            commits.append(QJsonObject{{"sha"_L1, c.sha}, {"date"_L1, c.date.toString(Qt::ISODate)}});
        series.insert(it.key(), QJsonObject{{"etag"_L1, QString::fromUtf8(it->etag)}, {"commits"_L1, commits}});
    }
    QJsonObject files;
    for (auto it = m_files.begin(); it != m_files.end(); ++it) {
        QJsonObject o;
        if (it->absent)
            o.insert("absent"_L1, true);
        if (it->version)
            o.insert("version"_L1, it->version->toString());
        if (it->size)
            o.insert("size"_L1, it->size);
        files.insert(it.key(), o);
    }
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(QJsonObject{{"format"_L1, 1}, {"series"_L1, series}, {"files"_L1, files}}).toJson());
    return file.commit();
}

VendorVersions::Summary VendorVersions::refresh(const LibraryDownloader::HttpFactory &http, const QSet<QString> &names)
{
    // Each vendor on its own thread with its own connection (as spec 05 S9).
    std::vector<Summary> results(size_t(m_sources.size()));
    {
        std::vector<std::jthread> threads;
        for (qsizetype i = 0; i < m_sources.size(); ++i) {
            const VendorSource &source = m_sources.at(i);
            const bool wanted = names.isEmpty() || std::ranges::any_of(source.series, [&](const SourceSeries &s) {
                return std::ranges::any_of(s.names, [&](const QString &n) { return names.contains(n); });
            });
            if (!wanted)
                continue; // nothing asked of this vendor: no request
            threads.emplace_back([&, i] {
                const std::unique_ptr<Http> client = http();
                for (const SourceSeries &series : m_sources.at(i).series) {
                    if (!names.isEmpty()
                        && std::ranges::none_of(series.names, [&](const QString &n) { return names.contains(n); }))
                        continue;
                    const Summary s = SeriesRefresh(*this, m_sources.at(i), series, *client, names).run();
                    results[size_t(i)].requests += s.requests;
                    results[size_t(i)].rangedReads += s.rangedReads;
                    results[size_t(i)].unreachable += s.unreachable;
                }
            });
        }
    }
    Summary summary;
    for (const Summary &r : results) {
        summary.requests += r.requests;
        summary.rangedReads += r.rangedReads;
        summary.unreachable += r.unreachable;
    }
    save();
    return summary;
}

QList<VendorRelease> VendorVersions::versions(const QString &name) const
{
    QMutexLocker lock(&m_mutex);
    QHash<Version, VendorRelease> releases;
    for (const VendorSource &source : m_sources) {
        for (const SourceSeries &series : source.series) {
            if (!series.names.contains(name))
                continue;
            const QString path = series.folder + u'/' + name;
            const SeriesState state = m_series.value(seriesKey(source.repository, series.folder));
            // Oldest first, so each version keeps the commit that released it.
            for (auto it = state.commits.crbegin(); it != state.commits.crend(); ++it) {
                const auto file = m_files.constFind(fileKey(source.repository, path, it->sha));
                if (file == m_files.cend() || !file->version || releases.contains(*file->version))
                    continue;
                releases.insert(*file->version,
                                {name, *file->version, it->date, source.repository, it->sha, path, file->size});
            }
        }
    }
    QList<VendorRelease> list = releases.values();
    std::ranges::sort(list, [](const VendorRelease &a, const VendorRelease &b) { return a.version > b.version; });
    return list;
}

QList<VendorRelease> VendorVersions::versionsFrom(const QString &name, const Version &floor) const
{
    QList<VendorRelease> list = versions(name);
    list.removeIf([&](const VendorRelease &r) { return r.version < floor; });
    return list;
}

std::optional<VendorRelease> VendorVersions::find(const QString &name, const Version &version) const
{
    for (const VendorRelease &r : versions(name)) {
        if (r.version == version)
            return r;
    }
    return std::nullopt;
}

std::optional<VendorRelease> VendorVersions::releaseAlongside(const QString &name, const VendorRelease &lead) const
{
    for (const VendorRelease &r : versions(name)) { // newest first
        if (r.repository == lead.repository && r.date <= lead.date)
            return r;
    }
    return std::nullopt;
}

// ---- Downloading a chosen release ----

FetchResult fetchRelease(const VendorRelease &release, LibraryStore &store, const AuthenticodeVerifier &verifier,
                         Http &http, const QList<VendorSource> &sources, const LibraryDownloader::Progress &progress)
{
    FetchResult result;
    const VendorSource *source = nullptr;
    const SourceSeries *series = nullptr;
    for (const VendorSource &s : sources) {
        if (s.repository != release.repository)
            continue;
        for (const SourceSeries &x : s.series) {
            if (x.names.contains(release.name) && release.path == x.folder + u'/' + release.name) {
                source = &s;
                series = &x;
            }
        }
    }
    const QString what = describeLibrary(release.name, release.version);
    if (!source) {
        result.error = u"%1 isn't from a known source"_s.arg(what);
        qCCritical(lcLibraries).noquote() << u"Can't download %1: it isn't from a known source"_s.arg(what);
        return result;
    }

    // The folder's listing at that commit gives each file's checksum and size (one request).
    ++result.requests;
    const HttpReply listingReply =
        http.get(githubApiUrl(release.repository, u"contents/"_s + series->folder, {{u"ref"_s, release.commit}}));
    if (listingReply.status != 200 || !listingReply.error.isEmpty()) {
        const QString why = listingReply.rateLimited ? u"GitHub's limit on requests was reached"_s
                            : listingReply.status    ? u"HTTP %1"_s.arg(listingReply.status)
                                                     : listingReply.error;
        result.error = u"can't reach %1's repository (%2)"_s.arg(source->vendor, why);
        qCWarning(lcLibraries).noquote() << u"Can't download %1: %2"_s.arg(what, result.error);
        return result;
    }
    QHash<QString, ListedFile> listing;
    for (const QJsonValue &v : QJsonDocument::fromJson(listingReply.body).array()) {
        const QJsonObject o = v.toObject();
        if (o.value("type"_L1).toString() == "file"_L1)
            listing.insert(o.value("name"_L1).toString().toLower(),
                           {o.value("path"_L1).toString(), o.value("sha"_L1).toString(), o.value("size"_L1).toInteger()});
    }

    // Every member of a set, from this one commit, or only the chosen file (spec 05 item 9).
    const QStringList names = series->asSet ? series->names : QStringList{release.name};
    struct Pending {
        QString name;
        ListedFile listed;
        Version version;
        std::unique_ptr<QTemporaryFile> file;
    };
    std::vector<Pending> pending;
    qint64 total = 0;
    for (const QString &name : names) {
        const auto listed = listing.constFind(name);
        if (listed == listing.cend()) {
            result.error = u"%1 isn't in %2 at that release"_s.arg(name, release.repository);
            qCCritical(lcLibraries).noquote() << u"Can't download %1: %2"_s.arg(what, result.error);
            return result;
        }
        total += store.find(name, listed->sha) ? 0 : listed->size;
    }
    qint64 received = 0;
    for (const QString &name : names) {
        const ListedFile listed = listing.value(name);
        if (const auto stored = store.find(name, listed.sha)) {
            result.added.append(*stored); // already kept
            continue;
        }
        QDir().mkpath(store.incomingFolder());
        auto file = std::make_unique<QTemporaryFile>(store.incomingFolder() + u"/XXXXXX.part"_s);
        if (!file->open()) {
            result.error = u"can't write the download: %1"_s.arg(file->errorString());
            qCCritical(lcLibraries).noquote() << u"Can't download %1: %2"_s.arg(what, result.error);
            return result;
        }
        const HttpReply reply = http.download(githubRawUrl(release.repository, release.commit, listed.path), file.get(),
                                              [&](qint64 n) {
                                                  received += n;
                                                  if (progress)
                                                      progress(received, total);
                                              });
        if (reply.status != 200 || !reply.error.isEmpty()) {
            result.error = u"the download failed (%1)"_s.arg(reply.status ? u"HTTP %1"_s.arg(reply.status) : reply.error);
            qCWarning(lcLibraries).noquote() << u"Can't download %1: %2"_s.arg(what, result.error);
            return result;
        }
        file->flush();
        const qint64 size = file->size();
        uchar *mapped = size > 0 ? file->map(0, size) : nullptr;
        const DownloadCheck check = checkDownload(mapped ? QByteArrayView(mapped, size) : QByteArrayView(), listed,
                                                  *source, verifier);
        if (mapped)
            file->unmap(mapped);
        if (!check.version) {
            result.error = u"%1 from %2 was rejected: %3"_s.arg(describeLibrary(name, {}), source->vendor, check.error);
            qCCritical(lcLibraries).noquote() << result.error + u". It was deleted; nothing else changed"_s;
            return result; // a set is kept whole or not at all
        }
        store.rememberVersion(listed.sha, *check.version);
        pending.push_back({name, listed, *check.version, std::move(file)});
    }

    for (Pending &p : pending) {
        StoredLibrary entry{p.name,           p.version,  p.listed.sha,
                            p.listed.size,    release.repository, release.commit,
                            series->asSet,    QDateTime::currentDateTimeUtc()};
        p.file->close();
        QString error;
        if (!store.add(entry, p.file->fileName(), &error)) {
            result.error = u"can't keep %1: %2"_s.arg(describeLibrary(p.name, p.version), error);
            qCCritical(lcLibraries).noquote() << u"Can't keep %1"_s.arg(result.error);
            return result;
        }
        p.file->setAutoRemove(false); // it is the store's now
        result.added.append(entry);
        qCInfo(lcLibraries).noquote()
            << u"%1 downloaded from %2"_s.arg(describeLibrary(p.name, p.version), source->vendor);
    }
    store.save();
    return result;
}

} // namespace ssu
