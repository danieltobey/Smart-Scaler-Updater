// Vendor version listing and downloading a chosen release (spec 06 V2, V3,
// design notes). GitHub is replaced by recorded commit lists
// (tests/fixtures/github) and, for the files, synthetic DLLs with a chosen
// version and the real DLLs copied by tests/fetch-real-dlls.sh. Never
// touches the network.

#include "ChoiceApplier.h"
#include "GameChoices.h"
#include "LibraryScanner.h"
#include "Originals.h"
#include "PeVersion.h"
#include "Scan.h"
#include "TestSupport.h"
#include "VendorVersions.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

const QString DlssRepo = u"NVIDIA/DLSS"_s;
const QString FsrRepo = u"GPUOpen-LibrariesAndSDKs/FidelityFX-SDK"_s;
const QString Api = u"https://api.github.com/repos/"_s;
const QString Raw = u"https://raw.githubusercontent.com/"_s;
const QString DlssCommits = Api + u"NVIDIA/DLSS/commits?path=lib/Windows_x86_64/rel&per_page=100"_s;
const QString FsrSetCommits = Api + u"GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/commits?path=Kits/FidelityFX/signedbin&per_page=100"_s;
const QByteArray CommitsEtag = "W/\"commits-1\"";

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QByteArray recorded(const QString &name)
{
    return readFile(test::fixturesDir() + u"/github/"_s + name);
}

QByteArray realDll(const QString &name)
{
    return readFile(test::fixturesDir() + u"/real-dlls/"_s + name);
}

QString fullCommit(const QString &recording, const QString &prefix)
{
    for (const QJsonValue &v : QJsonDocument::fromJson(recorded(recording)).array()) {
        const QString sha = v.toObject().value("sha"_L1).toString();
        if (sha.startsWith(prefix))
            return sha;
    }
    return {};
}

// A folder listing (contents API) holding one file with this content.
QJsonObject listed(const QString &folder, const QString &name, const QByteArray &file)
{
    return {{"name"_L1, name}, {"path"_L1, folder + u'/' + name}, {"type"_L1, u"file"_s},
            {"sha"_L1, gitBlobSha(file)}, {"size"_L1, file.size()}};
}

// Commits of NVIDIA/DLSS's rel folder, from the recorded list.
const QString C310_9_1 = fullCommit(u"dlss-commits-rel.json"_s, u"374959484e"_s);
const QString C310_7_0 = fullCommit(u"dlss-commits-rel.json"_s, u"a291cc7d2c"_s);
const QString C310_6_0 = fullCommit(u"dlss-commits-rel.json"_s, u"d1bef2006b"_s);
const QString C310_5_3 = fullCommit(u"dlss-commits-rel.json"_s, u"982b0d19f9"_s);

class FakeGitHub {
public:
    struct Route {
        int status = 200;
        QByteArray body;
    };
    void route(const QString &url, const Route &r)
    {
        QMutexLocker lock(&m_mutex);
        m_routes.insert(url, r);
    }
    QStringList requested() const
    {
        QMutexLocker lock(&m_mutex);
        return m_requested;
    }
    qsizetype count(const QString &prefix) const
    {
        return std::ranges::count_if(requested(), [&](const QString &u) { return u.startsWith(prefix); });
    }
    void clearLog()
    {
        QMutexLocker lock(&m_mutex);
        m_requested.clear();
    }

    HttpReply serve(const QUrl &url, const QByteArray &etag, qint64 from = -1, qint64 length = 0)
    {
        const QString key = url.toString();
        Route r;
        {
            QMutexLocker lock(&m_mutex);
            m_requested.append(key);
            const auto it = m_routes.constFind(key);
            if (it == m_routes.cend())
                return {404, {}, {}, {}, false};
            r = *it;
        }
        HttpReply reply;
        reply.status = r.status;
        if (r.status != 200)
            return reply;
        if (key.contains(u"/commits?"_s)) {
            reply.etag = CommitsEtag;
            if (etag == CommitsEtag) {
                reply.status = 304;
                return reply;
            }
        }
        if (from >= 0) {
            reply.status = 206;
            reply.totalSize = r.body.size();
            reply.body = r.body.mid(from, length);
            return reply;
        }
        reply.body = r.body;
        return reply;
    }

private:
    mutable QMutex m_mutex;
    QHash<QString, Route> m_routes;
    QStringList m_requested;
};

class FakeHttp : public Http {
public:
    explicit FakeHttp(FakeGitHub &server) : m_server(server) {}
    HttpReply get(const QUrl &url, const QByteArray &etag) override { return m_server.serve(url, etag); }
    HttpReply download(const QUrl &url, QIODevice *out, const std::function<void(qint64)> &received) override
    {
        HttpReply r = m_server.serve(url, {});
        if (r.status == 200) {
            out->write(r.body);
            if (received)
                received(r.body.size());
            r.body.clear();
        }
        return r;
    }
    HttpReply getRange(const QUrl &url, qint64 from, qint64 length) override
    {
        return m_server.serve(url, {}, from, length);
    }

private:
    FakeGitHub &m_server;
};

QString dlssRaw(const QString &commit, const QString &name)
{
    return Raw + DlssRepo + u'/' + commit + u"/lib/Windows_x86_64/rel/"_s + name;
}

QByteArray dll(const Version &v)
{
    return test::makePe(v);
}

bool haveRealDlls()
{
    for (const QString &name : {u"dlss-310.9.1.dll"_s, u"dlssg-310.9.1-rel.dll"_s, u"fsr-loader-2.3.0.dll"_s,
                                u"fsr4-acbf.dll"_s})
        if (!QFile::exists(test::fixturesDir() + u"/real-dlls/"_s + name))
            return false;
    return true;
}

#define REQUIRE_REAL_DLLS()                                                                                            \
    if (!haveRealDlls())                                                                                               \
    QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh")

QList<VendorSource> dlssOnly()
{
    return {officialSources()[0]};
}

} // namespace

class TestVendorVersions : public QObject {
    Q_OBJECT
    AuthenticodeVerifier m_verifier;

    static LibraryDownloader::HttpFactory factory(FakeGitHub &server)
    {
        return [&server] { return std::make_unique<FakeHttp>(server); };
    }

    // DLSS's recorded commits; nvngx_dlss.dll at four of them (two the same version).
    static void dlssServer(FakeGitHub &server)
    {
        server.route(DlssCommits, {200, recorded(u"dlss-commits-rel.json"_s)});
        server.route(dlssRaw(C310_9_1, u"nvngx_dlss.dll"_s), {200, realDll(u"dlss-310.9.1.dll"_s)});
        server.route(dlssRaw(C310_7_0, u"nvngx_dlss.dll"_s), {200, dll(ver(310, 7, 0, 0))});
        server.route(dlssRaw(C310_6_0, u"nvngx_dlss.dll"_s), {200, dll(ver(310, 6, 0, 0))});
        server.route(dlssRaw(C310_5_3, u"nvngx_dlss.dll"_s), {200, dll(ver(310, 6, 0, 0))}); // re-released
    }

private Q_SLOTS:
    // The callback reader gives the same version as reading the whole file.
    void rangedVersionRead()
    {
        REQUIRE_REAL_DLLS();
        const QByteArray file = realDll(u"dlss-310.9.1.dll"_s);
        int reads = 0;
        const PeRead read = [&](qint64 offset, char *out, qint64 length) {
            ++reads;
            if (offset < 0 || offset + length > file.size())
                return false;
            std::memcpy(out, file.constData() + offset, size_t(length));
            return true;
        };
        const PeVersionResult r = readPeVersion(read, file.size());
        QVERIFY2(r.version, qPrintable(r.error));
        QCOMPARE(*r.version, *readPeVersion(file).version);
        QCOMPARE(*r.version, ver(310, 9, 1, 0));
        QVERIFY(reads > 0);
        // A cut-off file is an error, not a crash.
        QVERIFY(!readPeVersion(read, 1000).version);
    }

    // V2: the commit list plus ranged reads give each release's version; a
    // version seen at two commits is one release, the older commit's; files
    // missing at a commit are skipped. Only the names asked for are read.
    void listing()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        dlssServer(server);
        VendorVersions versions(dir.filePath(u"v.json"_s), dlssOnly());
        const VendorVersions::Summary s = versions.refresh(factory(server), {u"nvngx_dlss.dll"_s});
        QCOMPARE(s.requests, 1);
        QCOMPARE(s.unreachable, 0);
        QVERIFY(s.rangedReads >= 23); // one or more per commit, also those without the file
        QVERIFY(s.rangedReads <= 23 + 4 * 3); // a few blocks per file, never the whole file
        QCOMPARE(server.count(Raw + DlssRepo + u'/'), qsizetype(s.rangedReads));
        // Nothing read for the frame generation and ray reconstruction files.
        QCOMPARE(server.count(dlssRaw(C310_9_1, u"nvngx_dlssg.dll"_s)), 0);

        const QList<VendorRelease> list = versions.versions(u"nvngx_dlss.dll"_s);
        QCOMPARE(list.size(), 3);
        QCOMPARE(list[0].version, ver(310, 9, 1, 0));
        QCOMPARE(list[0].commit, C310_9_1);
        QCOMPARE(list[0].date.date(), QDate(2026, 9, 8));
        QCOMPARE(list[0].path, u"lib/Windows_x86_64/rel/nvngx_dlss.dll"_s);
        QCOMPARE(list[0].repository, DlssRepo);
        QVERIFY(list[0].size > 0);
        QCOMPARE(list[1].version, ver(310, 7, 0, 0));
        QCOMPARE(list[2].version, ver(310, 6, 0, 0));
        QCOMPARE(list[2].commit, C310_5_3); // the older commit released it

        // Q7: nothing below the game's launch version.
        const QList<VendorRelease> from = versions.versionsFrom(u"nvngx_dlss.dll"_s, ver(310, 7, 0, 0));
        QCOMPARE(from.size(), 2);
        QCOMPARE(versions.find(u"nvngx_dlss.dll"_s, ver(310, 7, 0, 0))->commit, C310_7_0);
        QVERIFY(!versions.find(u"nvngx_dlss.dll"_s, ver(310, 7, 128, 0)));
    }

    // Design notes: everything is cached; a later refresh costs one
    // conditional request and no ranged reads, also after a restart.
    void cached()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        dlssServer(server);
        {
            VendorVersions versions(dir.filePath(u"v.json"_s), dlssOnly());
            versions.refresh(factory(server), {u"nvngx_dlss.dll"_s});
        }
        server.clearLog();
        VendorVersions versions(dir.filePath(u"v.json"_s), dlssOnly());
        QVERIFY(versions.load());
        QCOMPARE(versions.versions(u"nvngx_dlss.dll"_s).size(), 3); // known before any request
        const VendorVersions::Summary s = versions.refresh(factory(server), {u"nvngx_dlss.dll"_s});
        QCOMPARE(s.requests, 1);
        QCOMPARE(s.rangedReads, 0);
        QCOMPARE(server.requested(), QStringList{DlssCommits});
        QCOMPARE(versions.versions(u"nvngx_dlss.dll"_s).size(), 3);
    }

    // S9: an unreachable repository keeps what is known and logs a warning;
    // nothing is asked of vendors whose libraries weren't asked for.
    void unreachable()
    {
        QTemporaryDir dir;
        FakeGitHub server;
        server.route(DlssCommits, {500, {}});
        VendorVersions versions(dir.filePath(u"v.json"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Can't list NVIDIA's releases.*HTTP 500"_s));
        const VendorVersions::Summary s = versions.refresh(factory(server), {u"nvngx_dlss.dll"_s});
        QCOMPARE(s.unreachable, 1);
        QVERIFY(versions.versions(u"nvngx_dlss.dll"_s).isEmpty());
        QCOMPARE(server.requested(), QStringList{DlssCommits}); // not AMD's or Intel's
    }

    // V3: a chosen release is downloaded at its commit, checked, and kept.
    void fetchChosen()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        const QByteArray dlssg = realDll(u"dlssg-310.9.1-rel.dll"_s);
        server.route(Api + DlssRepo + u"/contents/lib/Windows_x86_64/rel?ref="_s + C310_9_1,
                     {200, recorded(u"dlss-rel-v310.9.1.json"_s)});
        server.route(dlssRaw(C310_9_1, u"nvngx_dlssg.dll"_s), {200, dlssg});
        LibraryStore store(dir.path());
        FakeHttp http(server);
        const VendorRelease release{u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0), {}, DlssRepo, C310_9_1,
                                    u"lib/Windows_x86_64/rel/nvngx_dlssg.dll"_s, dlssg.size()};
        const FetchResult r = fetchRelease(release, store, m_verifier, http);
        QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
        QCOMPARE(r.requests, 1);
        QCOMPARE(r.added.size(), 1);
        const auto stored = store.newest(u"nvngx_dlssg.dll"_s);
        QVERIFY(stored);
        QCOMPARE(stored->version, ver(310, 9, 1, 0));
        QCOMPARE(stored->tag, C310_9_1);
        QCOMPARE(readFile(store.filePath(*stored)), dlssg);

        // Already in the store: no download.
        server.clearLog();
        const FetchResult again = fetchRelease(release, store, m_verifier, http);
        QVERIFY(again.error.isEmpty());
        QCOMPARE(server.count(Raw), 0);
    }

    // V3 with spec 05 S4: a changed file (listed as if it were the real one)
    // is rejected, and the store stays as it was.
    void fetchTampered()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        QByteArray dlssg = realDll(u"dlssg-310.9.1-rel.dll"_s);
        dlssg[dlssg.size() / 2] = char(dlssg[dlssg.size() / 2] ^ 0x55);
        const QString folder = u"lib/Windows_x86_64/rel"_s;
        server.route(Api + DlssRepo + u"/contents/lib/Windows_x86_64/rel?ref="_s + C310_9_1,
                     {200, QJsonDocument(QJsonArray{listed(folder, u"nvngx_dlssg.dll"_s, dlssg)}).toJson()});
        server.route(dlssRaw(C310_9_1, u"nvngx_dlssg.dll"_s), {200, dlssg});
        LibraryStore store(dir.path());
        FakeHttp http(server);
        const VendorRelease release{u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0), {}, DlssRepo, C310_9_1,
                                    folder + u"/nvngx_dlssg.dll"_s, dlssg.size()};
        QTest::ignoreMessage(QtCriticalMsg, QRegularExpression(u"rejected: its signature isn't valid"_s));
        const FetchResult r = fetchRelease(release, store, m_verifier, http);
        QVERIFY(r.error.contains(u"signature"_s));
        QVERIFY(store.entries().isEmpty());
        QVERIFY(QDir(store.incomingFolder()).entryList(QDir::Files).isEmpty());
    }

    // V1/V3: an FSR SDK 2.x release comes as its whole set from one commit,
    // or not at all. (The loader is the repository's own; the upscaler is a
    // game's copy listed as if it were, as in spec 05's test.)
    void fetchFsrSet()
    {
        REQUIRE_REAL_DLLS();
        QList<VendorSource> sources{officialSources()[1]};
        sources[0].series[0].names = {u"amd_fidelityfx_loader_dx12.dll"_s, u"amd_fidelityfx_upscaler_dx12.dll"_s};
        const QString commit = fullCommit(u"fidelityfx-commits-signedbin.json"_s, u"60f4ea8190"_s); // SDK 2.3.0
        QVERIFY(!commit.isEmpty());
        const QString folder = u"Kits/FidelityFX/signedbin"_s;
        const QByteArray loader = realDll(u"fsr-loader-2.3.0.dll"_s);
        const QByteArray upscaler = realDll(u"fsr4-acbf.dll"_s);
        const QString listing = Api + FsrRepo + u"/contents/"_s + folder + u"?ref="_s + commit;
        const QByteArray listingBody = QJsonDocument(QJsonArray{listed(folder, u"amd_fidelityfx_loader_dx12.dll"_s, loader),
                                                                listed(folder, u"amd_fidelityfx_upscaler_dx12.dll"_s, upscaler)})
                                           .toJson();
        const QString loaderUrl = Raw + FsrRepo + u'/' + commit + u'/' + folder + u"/amd_fidelityfx_loader_dx12.dll"_s;
        const QString upscalerUrl = Raw + FsrRepo + u'/' + commit + u'/' + folder + u"/amd_fidelityfx_upscaler_dx12.dll"_s;
        const VendorRelease release{u"amd_fidelityfx_upscaler_dx12.dll"_s, *readPeVersion(upscaler).version, {}, FsrRepo,
                                    commit, folder + u"/amd_fidelityfx_upscaler_dx12.dll"_s, upscaler.size()};
        {
            // One member can't be fetched: nothing is kept.
            QTemporaryDir dir;
            FakeGitHub server;
            server.route(listing, {200, listingBody});
            server.route(loaderUrl, {200, loader});
            server.route(upscalerUrl, {503, {}});
            LibraryStore store(dir.path());
            FakeHttp http(server);
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Can't download.*HTTP 503"_s));
            const FetchResult r = fetchRelease(release, store, m_verifier, http, sources);
            QVERIFY(!r.error.isEmpty());
            QVERIFY(store.entries().isEmpty());
        }
        {
            QTemporaryDir dir;
            FakeGitHub server;
            server.route(listing, {200, listingBody});
            server.route(loaderUrl, {200, loader});
            server.route(upscalerUrl, {200, upscaler});
            LibraryStore store(dir.path());
            FakeHttp http(server);
            const FetchResult r = fetchRelease(release, store, m_verifier, http, sources);
            QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
            QCOMPARE(r.added.size(), 2);
            const QList<StoredLibrary> stored = store.entries();
            QCOMPARE(stored.size(), 2);
            for (const StoredLibrary &e : stored) {
                QVERIFY(e.inSet);
                QCOMPARE(e.tag, commit);
            }
        }
    }
    // Spec 06 verification 2, end to end: picking a release that isn't
    // downloaded asks for it, it is listed, fetched and checked, then swapped
    // into the (fake) game folder.
    void pickUndownloadedVersion()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        const QString game = dir.filePath(u"Game"_s);
        test::writeDll(game + u"/nvngx_dlssg.dll"_s, ver(310, 6, 0, 0));
        const QByteArray original = readFile(game + u"/nvngx_dlssg.dll"_s);

        FakeGitHub server;
        const QByteArray dlssg = realDll(u"dlssg-310.9.1-rel.dll"_s);
        server.route(DlssCommits, {200, recorded(u"dlss-commits-rel.json"_s)});
        server.route(dlssRaw(C310_9_1, u"nvngx_dlssg.dll"_s), {200, dlssg});
        server.route(Api + DlssRepo + u"/contents/lib/Windows_x86_64/rel?ref="_s + C310_9_1,
                     {200, recorded(u"dlss-rel-v310.9.1.json"_s)});

        LibraryStore store(dir.filePath(u"store"_s));
        Originals originals(dir.filePath(u"originals"_s));
        GameChoices choices(dir.filePath(u"choices.json"_s));
        VendorVersions versions(dir.filePath(u"versions.json"_s), dlssOnly());
        ChoiceApplier applier(store, originals, choices, nullptr);
        applier.setVendorVersions(&versions);

        ScannedGame scanned;
        scanned.game.name = u"Game"_s;
        scanned.game.storeId = u"7"_s;
        scanned.game.folder = game;
        scanned.libraries = LibraryScanner(Catalogue::builtIn(), nullptr).scan(game);
        const QString key = gameKey(scanned.game);

        choices.setChoice(key, u"DLSS FG"_s, VersionChoice::specific(ver(310, 9, 1, 0)));
        const ApplyResult first = applier.apply(scanned, u"DLSS FG"_s);
        QCOMPARE(first.status, ApplyResult::NeedsDownload);
        QCOMPARE(readFile(game + u"/nvngx_dlssg.dll"_s), original);

        versions.refresh(factory(server), {u"nvngx_dlssg.dll"_s});
        QVERIFY(versions.find(u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0)));
        FakeHttp http(server);
        const QString error = fetchMissing(first.missing, versions, store, m_verifier, http);
        QVERIFY2(error.isEmpty(), qPrintable(error));

        const ApplyResult second = applier.apply(scanned, u"DLSS FG"_s);
        QCOMPARE(second.status, ApplyResult::Done);
        QCOMPARE(second.changed, 1);
        QCOMPARE(readFile(game + u"/nvngx_dlssg.dll"_s), dlssg);
        QCOMPARE(readFile(originals.filePath(*originals.find(key, u"nvngx_dlssg.dll"_s))), original);
    }
};

QTEST_GUILESS_MAIN(TestVendorVersions)
#include "tst_vendorversions.moc"
