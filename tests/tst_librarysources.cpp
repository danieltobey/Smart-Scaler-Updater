// Library sources, checks and the library store (spec 05, verification 1-5).
// GitHub is replaced by recorded responses (tests/fixtures/github) and the
// real DLLs copied by tests/fetch-real-dlls.sh, several of which are the very
// files the vendors' repositories hold. Never touches the network.

#include "LibrarySources.h"
#include "PeVersion.h"
#include "Scan.h"
#include "TestSupport.h"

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

const QString DlssApi = u"https://api.github.com/repos/NVIDIA/DLSS/"_s;
const QString FsrApi = u"https://api.github.com/repos/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/"_s;
const QString XessApi = u"https://api.github.com/repos/intel/xess/"_s;
const QString DlssgUrl = u"https://raw.githubusercontent.com/NVIDIA/DLSS/v310.9.1/lib/Windows_x86_64/rel/nvngx_dlssg.dll"_s;
const QString XessUrl = u"https://raw.githubusercontent.com/intel/xess/v3.0.2/bin/libxess.dll"_s;
const QString Fsr31Url = u"https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v1.1.4/PrebuiltSignedDLL/amd_fidelityfx_dx12.dll"_s;
const QString LoaderUrl = u"https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v2.3.0/Kits/FidelityFX/signedbin/amd_fidelityfx_loader_dx12.dll"_s;
const QString UpscalerUrl = u"https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v2.3.0/Kits/FidelityFX/signedbin/amd_fidelityfx_upscaler_dx12.dll"_s;
const QByteArray TagsEtag = "\"tags-1\"";

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QByteArray realDll(const QString &name)
{
    return readFile(test::fixturesDir() + u"/real-dlls/"_s + name);
}

QByteArray recorded(const QString &name)
{
    return readFile(test::fixturesDir() + u"/github/"_s + name);
}

// Rewrites one file's checksum and size in a recorded listing.
QByteArray relisted(const QByteArray &listing, const QString &name, const QByteArray &file)
{
    QJsonArray files = QJsonDocument::fromJson(listing).array();
    for (QJsonValueRef v : files) {
        QJsonObject o = v.toObject();
        if (o.value("name"_L1).toString() == name) {
            o.insert("sha"_L1, gitBlobSha(file));
            o.insert("size"_L1, file.size());
            v = o;
        }
    }
    return QJsonDocument(files).toJson();
}

// Serves recorded responses, shared by every vendor thread.
class FakeGitHub {
public:
    struct Route {
        int status = 200;
        QByteArray body;
        QString error; // with status 0: the network failed
    };

    FakeGitHub()
    {
        api(DlssApi + u"tags?per_page=100"_s, recorded(u"dlss-tags.json"_s));
        api(FsrApi + u"tags?per_page=100"_s, recorded(u"fidelityfx-tags.json"_s));
        api(XessApi + u"tags?per_page=100"_s, recorded(u"xess-tags.json"_s));
        api(DlssApi + u"contents/lib/Windows_x86_64/rel?ref=v310.9.1"_s, recorded(u"dlss-rel-v310.9.1.json"_s));
        api(FsrApi + u"contents/Kits/FidelityFX/signedbin?ref=v2.3.0"_s, recorded(u"fidelityfx-signedbin-v2.3.0.json"_s));
        api(FsrApi + u"contents/PrebuiltSignedDLL?ref=v1.1.4"_s, recorded(u"fidelityfx-prebuilt-v1.1.4.json"_s));
        api(XessApi + u"contents/bin?ref=v3.0.2"_s, recorded(u"xess-bin-v3.0.2.json"_s));
        // The real files that are byte for byte the repositories' own.
        route(DlssgUrl, {200, realDll(u"dlssg-310.9.1-rel.dll"_s), {}});
        route(XessUrl, {200, realDll(u"xess-acbf.dll"_s), {}});
        route(Fsr31Url, {200, realDll(u"fsr31-cyberpunk.dll"_s), {}});
        route(LoaderUrl, {200, realDll(u"fsr-loader-2.3.0.dll"_s), {}});
    }

    void api(const QString &url, const QByteArray &body) { route(url, {200, body, {}}); }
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
    qsizetype downloads() const
    {
        return std::ranges::count_if(requested(), [](const QString &u) { return u.contains(u"raw.githubusercontent"_s); });
    }
    void clearLog()
    {
        QMutexLocker lock(&m_mutex);
        m_requested.clear();
    }

    HttpReply serve(const QUrl &url, const QByteArray &etag, QIODevice *out)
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
        reply.error = r.error;
        if (r.status != 200)
            return reply;
        if (key.endsWith(u"/tags?per_page=100"_s)) {
            reply.etag = TagsEtag;
            if (etag == TagsEtag) {
                reply.status = 304;
                return reply;
            }
        }
        if (out)
            out->write(r.body);
        else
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
    HttpReply get(const QUrl &url, const QByteArray &etag) override { return m_server.serve(url, etag, nullptr); }
    HttpReply download(const QUrl &url, QIODevice *out, const std::function<void(qint64)> &received) override
    {
        const qint64 before = out->size();
        HttpReply r = m_server.serve(url, {}, out);
        if (received)
            received(out->size() - before);
        return r;
    }

private:
    FakeGitHub &m_server;
};

bool haveRealDlls()
{
    for (const QString &name : {u"dlssg-310.9.1-rel.dll"_s, u"dlssg-310.9.1-dev.dll"_s, u"xess-acbf.dll"_s,
                                u"fsr31-cyberpunk.dll"_s, u"fsr-loader-2.3.0.dll"_s, u"fsr4-acbf.dll"_s}) {
        if (!QFile::exists(test::fixturesDir() + u"/real-dlls/"_s + name))
            return false;
    }
    return true;
}

#define REQUIRE_REAL_DLLS()                                                                                            \
    if (!haveRealDlls())                                                                                               \
    QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh")

} // namespace

class TestLibrarySources : public QObject {
    Q_OBJECT
    AuthenticodeVerifier m_verifier;

    DownloadSummary run(FakeGitHub &server, LibraryStore &store, const QHash<QString, Version> &needed,
                        const QList<VendorSource> &sources = officialSources())
    {
        LibraryDownloader downloader(store, m_verifier, [&] { return std::make_unique<FakeHttp>(server); }, sources);
        return downloader.run(needed, {});
    }

private Q_SLOTS:
    void blobSha()
    {
        // `printf 'hello\n' | git hash-object --stdin`
        QCOMPARE(gitBlobSha("hello\n"), u"ce013625030ba8dba906f756967f9e9ca394464a"_s);
    }

    // Verification 1: the version comes from the file, not the tag: XeSS SDK
    // 3.0.2 holds libxess.dll 2.0.2. A known checksum isn't downloaded again.
    void versionFromFile()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        {
            LibraryStore store(dir.path());
            const DownloadSummary s = run(server, store, {{u"libxess.dll"_s, ver(1, 3, 0, 0)}});
            QCOMPARE(s.downloaded, QStringList{u"XeSS super resolution 2.0.2"_s});
            const auto stored = store.newest(u"libxess.dll"_s);
            QVERIFY(stored);
            QCOMPARE(stored->version, ver(2, 0, 2, 68));
            QCOMPARE(stored->tag, u"v3.0.2"_s);
            QCOMPARE(readFile(store.filePath(*stored)), realDll(u"xess-acbf.dll"_s));
            // Only Intel was asked: tags and one listing.
            QCOMPARE(server.requested().size(), 3);
        }
        server.clearLog();
        {
            // Next pass: nothing new, so only the tags are asked for, and they're unchanged.
            LibraryStore store(dir.path());
            QVERIFY(store.load());
            const DownloadSummary s = run(server, store, {{u"libxess.dll"_s, ver(1, 3, 0, 0)}});
            QVERIFY(s.downloaded.isEmpty());
            QCOMPARE(server.requested(), QStringList{XessApi + u"tags?per_page=100"_s});
        }
    }

    // A file that turns out not to be newer is read once and not kept; its
    // version is remembered, so it isn't downloaded again.
    void notNewerDownloadedOnce()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        LibraryStore store(dir.path());
        const QHash<QString, Version> needed{{u"libxess.dll"_s, ver(2, 0, 2, 68)}};
        QVERIFY(run(server, store, needed).downloaded.isEmpty());
        QCOMPARE(server.downloads(), 1);
        QVERIFY(store.entries().isEmpty());
        QCOMPARE(store.knownVersion(gitBlobSha(realDll(u"xess-acbf.dll"_s))), ver(2, 0, 2, 68));
        QVERIFY(run(server, store, needed).downloaded.isEmpty());
        QCOMPARE(server.downloads(), 1);
    }

    // Verification 2: DLSS and XeSS in the games but no FSR: only those are
    // fetched, and AMD's repository is never asked.
    void onlyWhatGamesUse()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        LibraryStore store(dir.path());
        const DownloadSummary s = run(server, store, {{u"nvngx_dlssg.dll"_s, ver(310, 6, 0, 0)},
                                                      {u"libxess.dll"_s, ver(1, 3, 0, 0)}});
        QCOMPARE(s.downloaded.size(), 2);
        QVERIFY(s.downloaded.contains(u"DLSS frame generation 310.9.1"_s));
        QCOMPARE(s.failedChecks, 0);
        for (const QString &url : server.requested())
            QVERIFY2(!url.contains(u"FidelityFX"_s), qPrintable(url));
        QCOMPARE(server.downloads(), 2);
        QCOMPARE(store.newest(u"nvngx_dlssg.dll"_s)->version, ver(310, 9, 1, 0));
        QVERIFY(!store.newest(u"nvngx_dlss.dll"_s)); // not in any game
    }

    // Verification 3: every way a download can be wrong is rejected, logged,
    // and leaves the store as it was.
    void rejected_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<QByteArray>("file");
        QTest::addColumn<bool>("relist"); // list the bad file's own checksum, so later checks are reached
        QTest::addColumn<QString>("reason");
        if (!haveRealDlls())
            return;
        const QByteArray xess = realDll(u"xess-acbf.dll"_s);
        QByteArray changed = xess;
        changed[1000] = char(changed[1000] ^ 1);
        const auto layout = readPeSignatureLayout(xess);
        QByteArray stripped = xess.first(layout->certificateTableOffset);
        test::put32(stripped, layout->certificateEntryOffset, 0);
        test::put32(stripped, layout->certificateEntryOffset + 4, 0);

        QTest::newRow("truncated") << XessUrl << xess.first(xess.size() / 2) << false << u"size"_s;
        QTest::newRow("changed byte") << XessUrl << changed << false << u"checksum"_s;
        QTest::newRow("changed byte, relisted") << XessUrl << changed << true << u"changed after it was signed"_s;
        QTest::newRow("stripped signature") << XessUrl << stripped << true << u"not signed"_s;
        QTest::newRow("another vendor's file") << XessUrl << realDll(u"fsr31-cyberpunk.dll"_s) << true
                                               << u"signed by Advanced Micro Devices, not Intel Corporation"_s;
        QTest::newRow("development build") << DlssgUrl << realDll(u"dlssg-310.9.1-dev.dll"_s) << true
                                           << u"development build"_s;
    }
    void rejected()
    {
        REQUIRE_REAL_DLLS();
        QFETCH(QString, url);
        QFETCH(QByteArray, file);
        QFETCH(bool, relist);
        QFETCH(QString, reason);
        QTemporaryDir dir;
        FakeGitHub server;
        server.route(url, {200, file, {}});
        const bool dlss = url == DlssgUrl;
        if (relist) {
            if (dlss)
                server.api(DlssApi + u"contents/lib/Windows_x86_64/rel?ref=v310.9.1"_s,
                           relisted(recorded(u"dlss-rel-v310.9.1.json"_s), u"nvngx_dlssg.dll"_s, file));
            else
                server.api(XessApi + u"contents/bin?ref=v3.0.2"_s,
                           relisted(recorded(u"xess-bin-v3.0.2.json"_s), u"libxess.dll"_s, file));
        }
        LibraryStore store(dir.path());
        QTest::ignoreMessage(QtCriticalMsg, QRegularExpression(u"was rejected: .*"_s + QRegularExpression::escape(reason)));
        const DownloadSummary s = run(server, store, {{dlss ? u"nvngx_dlssg.dll"_s : u"libxess.dll"_s, ver(1, 0, 0, 0)}});
        QCOMPARE(s.failedChecks, 1);
        QVERIFY(s.downloaded.isEmpty());
        QVERIFY(store.entries().isEmpty());
        // Nothing but the index is left in the store.
        QCOMPARE(QDir(dir.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden),
                 QStringList{u"index.json"_s});
    }

    // Verification 4: the FSR SDK 2.x files come as a set from one tag, or not
    // at all. (Tested with two of the set's files: the loader is the
    // repository's own; the upscaler is a game's copy, listed as if it were.)
    void fsrSet()
    {
        REQUIRE_REAL_DLLS();
        QList<VendorSource> sources{officialSources()[1]};
        sources[0].series[0].names = {u"amd_fidelityfx_loader_dx12.dll"_s, u"amd_fidelityfx_upscaler_dx12.dll"_s};
        const QByteArray upscaler = realDll(u"fsr4-acbf.dll"_s);
        const QString listing = FsrApi + u"contents/Kits/FidelityFX/signedbin?ref=v2.3.0"_s;
        const QByteArray relistedSet = relisted(recorded(u"fidelityfx-signedbin-v2.3.0.json"_s),
                                                u"amd_fidelityfx_upscaler_dx12.dll"_s, upscaler);
        {
            // The upscaler can't be fetched: the loader isn't kept either.
            QTemporaryDir dir;
            FakeGitHub server;
            server.api(listing, relistedSet);
            server.route(UpscalerUrl, {0, {}, u"connection reset"_s});
            LibraryStore store(dir.path());
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Can't reach AMD's repository.*connection reset"_s));
            const DownloadSummary s = run(server, store, {{u"amd_fidelityfx_upscaler_dx12.dll"_s, ver(3, 1, 0, 0)}}, sources);
            QVERIFY(s.downloaded.isEmpty());
            QCOMPARE(s.unreachable, 1);
            QVERIFY(store.entries().isEmpty());
        }
        {
            // Only the upscaler is in a game, but the loader comes with it.
            QTemporaryDir dir;
            FakeGitHub server;
            server.api(listing, relistedSet);
            server.route(UpscalerUrl, {200, upscaler, {}});
            LibraryStore store(dir.path());
            const DownloadSummary s = run(server, store, {{u"amd_fidelityfx_upscaler_dx12.dll"_s, ver(3, 1, 0, 0)}}, sources);
            QCOMPARE(s.downloaded.size(), 2);
            const QList<StoredLibrary> stored = store.entries();
            QCOMPARE(stored.size(), 2);
            for (const StoredLibrary &e : stored) {
                QVERIFY(e.inSet);
                QCOMPARE(e.tag, u"v2.3.0"_s);
            }
        }
    }

    // Verification 4: pruning keeps the newest and in-use versions.
    void pruning()
    {
        QTemporaryDir dir;
        LibraryStore store(dir.path());
        QTemporaryDir incoming;
        auto add = [&](const QString &name, const Version &v) {
            const QString path = incoming.filePath(u"x"_s);
            test::writeDll(path, v);
            QVERIFY(store.add({name, v, gitBlobSha(test::makePe(v)), 0, u"r"_s, u"t"_s, false, {}}, path));
        };
        add(u"nvngx_dlss.dll"_s, ver(310, 1, 0, 0));
        add(u"nvngx_dlss.dll"_s, ver(310, 6, 0, 0));
        add(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0));
        add(u"libxess.dll"_s, ver(1, 3, 0, 0));
        add(u"libxess.dll"_s, ver(2, 0, 2, 68));
        const QList<StoredLibrary> removed = store.prune({{u"nvngx_dlss.dll"_s, {ver(310, 1, 0, 0)}}});
        QCOMPARE(removed.size(), 2);
        QStringList left;
        for (const StoredLibrary &e : store.entries()) {
            QVERIFY(QFile::exists(store.filePath(e)));
            left.append(e.name + u' ' + e.version.toString());
        }
        left.sort();
        QCOMPARE(left, (QStringList{u"libxess.dll 2.0.2.68"_s, u"nvngx_dlss.dll 310.1.0.0"_s, u"nvngx_dlss.dll 310.9.1.0"_s}));
        QVERIFY(!QDir(dir.filePath(u"nvngx_dlss.dll/310.6.0.0"_s)).exists());

        // The index survives a reload.
        LibraryStore reloaded(dir.path());
        QVERIFY(reloaded.load());
        QCOMPARE(reloaded.entries().size(), 3);
        QCOMPARE(reloaded.newest(u"nvngx_dlss.dll"_s)->version, ver(310, 9, 1, 0));
    }

    // Verification 5: nothing is fetched before the task runs, or when no
    // game needs anything; a vendor that can't be reached doesn't stop the others.
    void noNetworkUntilNeeded()
    {
        QTemporaryDir dir;
        FakeGitHub server;
        LibraryStore store(dir.path());
        LibraryDownloader downloader(store, m_verifier, [&] { return std::make_unique<FakeHttp>(server); });
        QVERIFY(server.requested().isEmpty());
        const DownloadSummary s = downloader.run({}, {});
        QCOMPARE(s.requests, 0);
        QVERIFY(server.requested().isEmpty());
    }

    void failingVendor()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        server.route(DlssApi + u"tags?per_page=100"_s, {0, {}, u"host not found"_s});
        server.route(FsrApi + u"tags?per_page=100"_s, {403, {}, {}});
        LibraryStore store(dir.path());
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Can't reach NVIDIA's repository.*host not found"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Can't reach AMD's repository.*HTTP 403"_s));
        const DownloadSummary s = run(server, store, {{u"nvngx_dlssg.dll"_s, ver(310, 6, 0, 0)},
                                                      {u"amd_fidelityfx_dx12.dll"_s, ver(1, 0, 0, 0)},
                                                      {u"libxess.dll"_s, ver(1, 3, 0, 0)}});
        QCOMPARE(s.unreachable, 2);
        QCOMPARE(s.downloaded, QStringList{u"XeSS super resolution 2.0.2"_s});
    }

    // Spec 07 U5, U7: what the download pass is asked for. A development
    // build needs the release of its own version; DLSS is left out without an
    // NVIDIA card, but not when no card can be read.
    void oldestInGamesRules()
    {
        const auto file = [](const QString &name, const Version &v, bool development = false) {
            LibraryFile f;
            f.relativePath = name;
            f.entry = Catalogue::builtIn().match(name);
            f.version = v;
            f.developmentBuild = development;
            return f;
        };
        ScannedGame a;
        a.libraries.files = {file(u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0), true),
                             file(u"nvngx_dlss.dll"_s, ver(310, 2, 0, 0)), file(u"libxess.dll"_s, ver(1, 3, 0, 0)),
                             file(u"sl.interposer.dll"_s, ver(2, 7, 0, 0))};
        ScannedGame b;
        b.libraries.files = {file(u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0)), file(u"nvngx_dlss.dll"_s, ver(310, 3, 0, 0))};

        const QHash<QString, Version> any = oldestInGames({a, b}); // no readable card: nothing left out
        QCOMPARE(any.size(), 3);
        QVERIFY(any.value(u"nvngx_dlssg.dll"_s) < ver(310, 9, 1, 0));
        QVERIFY(any.value(u"nvngx_dlssg.dll"_s) > ver(310, 9, 0, 0));
        QCOMPARE(any.value(u"nvngx_dlss.dll"_s), ver(310, 2, 0, 0));
        QVERIFY(!any.contains(u"sl.interposer.dll"_s)); // Streamline is never upgraded (U9)

        GpuVendors nvidia;
        nvidia.nvidia = true;
        nvidia.intel = true;
        QCOMPARE(oldestInGames({a, b}, nvidia), any);

        GpuVendors amd;
        amd.amd = true;
        const QHash<QString, Version> noDlss = oldestInGames({a, b}, amd);
        QCOMPARE(noDlss.keys(), QStringList{u"libxess.dll"_s});
    }

    // Spec 07 U7: a game's development build of DLSS FG 310.9.1 makes the
    // pass fetch the release build of the same version.
    void releaseForDevelopmentBuild()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        const QString game = dir.filePath(u"Game"_s);
        test::writeFile(game + u"/nvngx_dlssg.dll"_s, realDll(u"dlssg-310.9.1-dev.dll"_s));
        ScannedGame scanned;
        scanned.libraries = LibraryScanner(Catalogue::builtIn(), nullptr).scan(game);
        QCOMPARE(scanned.libraries.files.size(), 1);
        QVERIFY(scanned.libraries.files[0].developmentBuild);
        FakeGitHub server;
        LibraryStore store(dir.filePath(u"store"_s));
        GpuVendors nvidia;
        nvidia.nvidia = true;
        const DownloadSummary s = run(server, store, oldestInGames({scanned}, nvidia));
        QCOMPARE(s.downloaded, QStringList{u"DLSS frame generation 310.9.1"_s});
        QCOMPARE(readFile(store.filePath(*store.newest(u"nvngx_dlssg.dll"_s))), realDll(u"dlssg-310.9.1-rel.dll"_s));

        // Without an NVIDIA card nothing is asked for at all.
        server.clearLog();
        GpuVendors amd;
        amd.amd = true;
        LibraryStore other(dir.filePath(u"other"_s));
        QCOMPARE(run(server, other, oldestInGames({scanned}, amd)).requests, 0);
        QVERIFY(server.requested().isEmpty());
    }

    // FSR 3.1's single file comes from the newest 1.1.x tag.
    void fsr31()
    {
        REQUIRE_REAL_DLLS();
        QTemporaryDir dir;
        FakeGitHub server;
        LibraryStore store(dir.path());
        const DownloadSummary s = run(server, store, {{u"amd_fidelityfx_dx12.dll"_s, ver(1, 0, 0, 0)}});
        QCOMPARE(s.downloaded.size(), 1);
        QCOMPARE(store.newest(u"amd_fidelityfx_dx12.dll"_s)->tag, u"v1.1.4"_s);
        QVERIFY(server.requested().contains(Fsr31Url));
    }
};

QTEST_GUILESS_MAIN(TestLibrarySources)
#include "tst_librarysources.moc"
