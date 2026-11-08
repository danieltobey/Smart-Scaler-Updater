// The game panel's version choices (spec 06 phase 2; verification 1-5): the
// selector rows, picks applied on the worker, what runs after a scan, Restore
// all. Fake game folders in a temporary folder only (CLAUDE.md rule 6);
// GitHub is replaced by recorded responses (tests/fixtures/github).

#include "ChoiceController.h"
#include "FakeGitHub.h"
#include "LibraryRecords.h"
#include "LibraryScanner.h"
#include "LibraryStore.h"
#include "Log.h"
#include "LogModel.h"
#include "PortalPaths.h"
#include "TestSupport.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

using namespace Qt::StringLiterals;
using namespace ssu;
using namespace ssu::test;

namespace {

bool haveRealDlls()
{
    return QFile::exists(fixturesDir() + u"/real-dlls/dlssg-310.9.1-rel.dll"_s);
}

#define REQUIRE_REAL_DLLS()                                                                                            \
    if (!haveRealDlls())                                                                                               \
    QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh")

QList<VendorSource> dlssOnly()
{
    return {officialSources()[0]};
}

} // namespace

class TestChoiceController : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<FakeGitHub> m_server;
    std::unique_ptr<LibraryRecords> m_records;
    std::unique_ptr<ChoiceController> m_controller;
    std::unique_ptr<LogModel> m_log;

    QString data() const { return m_dir->filePath(u"data"_s); }
    QString library() const { return m_dir->filePath(u"steamapps/common"_s); }
    QString gameFolder() const { return library() + u"/Game"_s; }
    QString dlssPath() const { return gameFolder() + u"/bin/nvngx_dlss.dll"_s; }

    void makeController()
    {
        m_controller.reset();
        m_controller = std::make_unique<ChoiceController>(
            data(), m_records.get(), [this] { return std::make_unique<FakeHttp>(*m_server); }, dlssOnly());
    }

    ScannedGame scan(InstallState state = InstallState::Installed) const
    {
        ScannedGame g;
        g.game.name = u"Game"_s;
        g.game.storeId = u"100"_s;
        g.game.folder = gameFolder();
        g.game.installState = state;
        g.libraries = LibraryScanner(Catalogue::builtIn(), nullptr).scan(gameFolder());
        return g;
    }

    QString key() const { return u"steam:100"_s; }

    // A synthetic vendor file in the library store.
    QByteArray stock(const Version &v)
    {
        LibraryStore store(m_controller->storeRoot());
        store.load();
        const QByteArray bytes = makePe(v) + "stocked";
        const QString incoming = m_dir->filePath(u"incoming.dll"_s);
        writeFile(incoming, bytes);
        StoredLibrary e;
        e.name = u"nvngx_dlss.dll"_s;
        e.version = v;
        e.size = bytes.size();
        e.repository = DlssRepo;
        e.tag = v.toString();
        QString error;
        [&] { QVERIFY2(store.add(e, incoming, &error), qPrintable(error)); }();
        return bytes;
    }

    // The recorded DLSS commits and the file at four of them.
    void routeDlss()
    {
        m_server->route(DlssCommits, {200, recorded(u"dlss-commits-rel.json"_s)});
        m_server->route(dlssRaw(C310_9_1, u"nvngx_dlss.dll"_s), {200, realDll(u"dlss-310.9.1.dll"_s)});
        m_server->route(dlssRaw(C310_7_0, u"nvngx_dlss.dll"_s), {200, makePe(ver(310, 7, 0, 0))});
        m_server->route(dlssRaw(C310_6_0, u"nvngx_dlss.dll"_s), {200, makePe(ver(310, 6, 0, 0))});
        m_server->route(dlssRaw(C310_5_3, u"nvngx_dlss.dll"_s), {200, makePe(ver(310, 6, 0, 0))});
        m_server->route(Api + DlssRepo + u"/contents/lib/Windows_x86_64/rel?ref="_s + C310_9_1,
                       {200, recorded(u"dlss-rel-v310.9.1.json"_s)});
    }

    void refreshLists()
    {
        m_controller->vendorVersions().refresh([this] { return std::make_unique<FakeHttp>(*m_server); },
                                               {u"nvngx_dlss.dll"_s});
    }

    SelectorRow dlssRow(const ScannedGame &game) const
    {
        for (const SelectorRow &r : m_controller->rows(game)) {
            if (r.selector == u"DLSS"_s)
                return r;
        }
        return {};
    }

    static QStringList describe(const SelectorRow &row)
    {
        QStringList out;
        for (const SelectorEntry &e : row.entries) {
            QString s = e.kind == SelectorEntry::Latest ? u"Latest"_s
                        : e.kind == SelectorEntry::Original ? u"Original"_s
                                                            : u"Release"_s;
            if (e.version)
                s += u' ' + e.version->toString();
            if (e.downloaded)
                s += u" d"_s;
            if (e.original)
                s += u" o"_s;
            out << s;
        }
        return out;
    }

    void runPick(const QString &selector, const VersionChoice &choice, const ScannedGame &game)
    {
        QSignalSpy finished(m_controller.get(), &ChoiceController::finished);
        m_controller->pick(game, selector, choice);
        QVERIFY(finished.wait(20000));
    }

    bool loggedImportantError()
    {
        QCoreApplication::processEvents();
        return std::ranges::any_of(m_log->entries(), [](const LogEntry &e) {
            return e.important && e.type == LogType::Error && e.source == u"Game"_s;
        });
    }

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<FakeGitHub>();
        m_log = std::make_unique<LogModel>(m_dir->filePath(u"log.jsonl"_s));
        installLogHandler(m_log.get());
        m_records = std::make_unique<LibraryRecords>(m_dir->filePath(u"data/libraries.json"_s));
        // DLSS 310.7.128: a build NVIDIA never published (spec 06 facts).
        writeDll(dlssPath(), ver(310, 7, 128, 0));
        routeDlss();
        makeController();
    }

    void cleanup()
    {
        m_controller.reset();
        installLogHandler(nullptr);
    }

    // Spec 04 W10, verification 9: data saved under a document-portal path
    // moves to the real path at start; a path the portal can't resolve stays.
    void portalPathsTranslated()
    {
        const QString real = m_dir->filePath(u"real/Rockstar Games"_s);
        writeDll(real + u"/Gta/nvngx_dlss.dll"_s, ver(310, 4, 0, 0));
        const QString portal = u"/run/flatpak/doc/abc123/Rockstar Games/Gta"_s;
        const QString lost = u"/run/user/1000/doc/gone/Old/Game"_s;
        const QString portalKey = u"folder:"_s + portal;
        const QString lostKey = u"folder:"_s + lost;
        {
            QJsonObject folders{{portalKey, portal}, {lostKey, lost}};
            QDir().mkpath(data());
            QFile f(data() + u"/game-folders.json"_s);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QJsonDocument(folders).toJson());
        }
        makeController();
        m_controller->choices().setChoice(portalKey, u"DLSS"_s, VersionChoice::original());
        m_controller->choices().setFilesPutBack(portalKey, true);
        m_controller->choices().setChoice(lostKey, u"DLSS"_s, VersionChoice::original());
        QVERIFY(m_controller->originals().keep(portalKey, real + u"/Gta"_s, u"nvngx_dlss.dll"_s));

        const DocumentHostPaths lookup = [&](const QString &id) { return id == u"abc123"_s ? real : QString(); };
        m_controller->translatePortalPaths([&](const QString &path) { return hostPath(path, lookup); });

        const QString realKey = u"folder:"_s + real + u"/Gta"_s;
        QCOMPARE(m_controller->choices().choice(realKey, u"DLSS"_s).kind, VersionChoice::Original);
        QVERIFY(m_controller->choices().filesPutBack(realKey));
        QCOMPARE(m_controller->choices().choice(portalKey, u"DLSS"_s).kind, VersionChoice::Latest);
        QVERIFY(m_controller->originals().find(realKey, u"nvngx_dlss.dll"_s).has_value());
        QVERIFY(m_controller->originals().forGame(portalKey).isEmpty());
        QCOMPARE(m_controller->choices().choice(lostKey, u"DLSS"_s).kind, VersionChoice::Original); // unresolved
        QFile f(data() + u"/game-folders.json"_s);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject saved = QJsonDocument::fromJson(f.readAll()).object();
        QCOMPARE(saved.value(realKey).toString(), real + u"/Gta"_s);
        QVERIFY(!saved.contains(portalKey));
        QCOMPARE(saved.value(lostKey).toString(), lost);
    }

    // Verification 1: Latest, the releases down to the launch version, Original.
    void rowsWithUnpublishedOriginal()
    {
        // No list yet: Latest and Original only.
        QCOMPARE(describe(dlssRow(scan())), (QStringList{u"Latest 310.7.128.0"_s, u"Original 310.7.128.0 o"_s}));

        refreshLists();
        SelectorRow row = dlssRow(scan());
        QCOMPARE(describe(row), (QStringList{u"Latest 310.7.128.0"_s, u"Release 310.9.1.0"_s,
                                             u"Original 310.7.128.0 o"_s}));
        QCOMPARE(row.current, 0);
        QVERIFY(row.entries.at(1).date.isValid());
        QCOMPARE(row.entries.at(1).choice(), VersionChoice::specific(ver(310, 9, 1, 0)));
        QCOMPARE(row.entries.at(2).choice(), VersionChoice::original());

        // A newer stored version: Latest means it, marked downloaded.
        stock(ver(310, 9, 1, 0));
        row = dlssRow(scan());
        QCOMPARE(describe(row), (QStringList{u"Latest 310.9.1.0 d"_s, u"Release 310.9.1.0 d"_s,
                                             u"Original 310.7.128.0 o"_s}));
        // Only the selectors the game has.
        QCOMPARE(m_controller->rows(scan()).size(), 1);
    }

    // V6, Q7: a DLSS Updater backup beside the file is the launch version, even
    // before SSU has kept anything: the list goes down to it, and Latest is the
    // newer file DLSS Updater put there (found on Daniel's copies, 2026-10-07).
    void rowsFromDlssUpdaterBackup()
    {
        writeDll(dlssPath(), ver(310, 9, 1, 0));
        writeDll(gameFolder() + u"/bin/nvngx_dlss.dlsss"_s, ver(310, 6, 0, 0));
        refreshLists();
        const SelectorRow row = dlssRow(scan());
        QCOMPARE(describe(row), (QStringList{u"Latest 310.9.1.0"_s, u"Release 310.9.1.0"_s, u"Release 310.7.0.0"_s,
                                             u"Release 310.6.0.0 o"_s}));
        QCOMPARE(row.entries.at(3).choice(), VersionChoice::original());
    }

    // V2: Original is dated by its build, read from the DLSS Updater backup.
    void originalDatedByBuild()
    {
        writeDll(dlssPath(), ver(310, 9, 1, 0));
        QByteArray backup = makePe(ver(310, 7, 128, 0));
        put32(backup, 0x48, 1749686400); // built 2025-06-12
        writeFile(gameFolder() + u"/bin/nvngx_dlss.dlsss"_s, backup);
        const SelectorRow row = dlssRow(scan());
        QCOMPARE(row.entries.last().kind, SelectorEntry::Original);
        QCOMPARE(*row.entries.last().version, ver(310, 7, 128, 0));
        QCOMPARE(row.entries.last().date, QDateTime::fromSecsSinceEpoch(1749686400, QTimeZone::UTC).toLocalTime().date());
        QVERIFY(!row.entries.first().date.isValid()); // Latest stays undated
    }

    // V2: an original that is a vendor release is one entry with both marks; picking it is Original.
    void mergedOriginal()
    {
        writeDll(dlssPath(), ver(310, 6, 0, 0));
        refreshLists();
        m_controller->choices().setChoice(key(), u"DLSS"_s, VersionChoice::original());
        const SelectorRow row = dlssRow(scan());
        QCOMPARE(describe(row), (QStringList{u"Latest 310.6.0.0"_s, u"Release 310.9.1.0"_s, u"Release 310.7.0.0"_s,
                                             u"Release 310.6.0.0 o"_s}));
        QCOMPARE(row.current, 3);
        QCOMPARE(row.entries.at(3).choice(), VersionChoice::original());
    }

    // V4, V5: notes and ratings per version, shown on the entries; a lock outside the list still shows.
    void notesAndLocks()
    {
        refreshLists();
        const ScannedGame game = scan();
        m_controller->setNote(game, u"DLSS"_s, ver(310, 9, 1, 0), u"ghosting"_s);
        m_controller->setRating(game, u"DLSS"_s, ver(310, 7, 128, 0), Rating::Up);
        m_controller->choices().setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 8, 0, 0)));
        const SelectorRow row = dlssRow(game);
        QCOMPARE(describe(row), (QStringList{u"Latest 310.7.128.0"_s, u"Release 310.9.1.0"_s, u"Release 310.8.0.0"_s,
                                             u"Original 310.7.128.0 o"_s}));
        QCOMPARE(row.current, 2);
        QCOMPARE(row.entries.at(1).note, u"ghosting"_s);
        QCOMPARE(row.entries.at(3).rating, Rating::Up);
        QCOMPARE(row.entries.at(0).rating, Rating::Up); // Latest shows its version's
    }

    // Verification 2: picking an undownloaded release lists, downloads, checks and swaps it.
    void pickDownloadsAndSwaps()
    {
        REQUIRE_REAL_DLLS();
        const QString dlssg = gameFolder() + u"/bin/nvngx_dlssg.dll"_s;
        writeDll(dlssg, ver(310, 6, 0, 0));
        const QByteArray original = readFile(dlssg);
        const QByteArray vendor = realDll(u"dlssg-310.9.1-rel.dll"_s);
        m_server->route(dlssRaw(C310_9_1, u"nvngx_dlssg.dll"_s), {200, vendor});

        QSignalSpy updated(m_controller.get(), &ChoiceController::gameUpdated);
        runPick(u"DLSS FG"_s, VersionChoice::specific(ver(310, 9, 1, 0)), scan());
        QCOMPARE(readFile(dlssg), vendor);
        QCOMPARE(m_controller->choices().choice(key(), u"DLSS FG"_s), VersionChoice::specific(ver(310, 9, 1, 0)));
        const auto kept = m_controller->originals().find(key(), u"bin/nvngx_dlssg.dll"_s);
        QVERIFY(kept);
        QCOMPARE(readFile(m_controller->originals().filePath(*kept)), original);
        QCOMPARE(readFile(dlssPath()), makePe(ver(310, 7, 128, 0))); // the other selector untouched
        // The game was scanned again: the table and panel show the new version.
        QCOMPARE(updated.size(), 1);
        const ScannedGame again = updated.first().first().value<ScannedGame>();
        const auto file = std::ranges::find_if(again.libraries.files, [](const LibraryFile &f) {
            return f.relativePath == u"bin/nvngx_dlssg.dll"_s;
        });
        QVERIFY(file != again.libraries.files.end());
        QCOMPARE(file->version, ver(310, 9, 1, 0));
        QVERIFY(!file->wentDownFrom);
        for (const SelectorRow &row : m_controller->rows(again)) {
            QVERIFY(!row.busy);
            QVERIFY(row.status.isEmpty());
            if (row.selector == u"DLSS FG"_s)
                QCOMPARE(row.entries.at(row.current).version, ver(310, 9, 1, 0));
        }
        QVERIFY(!loggedImportantError());
    }

    // Verification 2: a download that fails its checks puts the previous choice back.
    void failedCheckReverts()
    {
        m_server->route(dlssRaw(C310_9_1, u"nvngx_dlss.dll"_s), {200, makePe(ver(310, 9, 1, 0)) + "tampered"});
        const QByteArray before = readFile(dlssPath());
        runPick(u"DLSS"_s, VersionChoice::specific(ver(310, 9, 1, 0)), scan());
        QCOMPARE(readFile(dlssPath()), before);
        QCOMPARE(m_controller->choices().choice(key(), u"DLSS"_s), VersionChoice::latest());
        const SelectorRow row = dlssRow(scan());
        QCOMPARE(row.current, 0);
        QVERIFY2(row.status.startsWith(u"Couldn't change it"_s), qPrintable(row.status));
        QVERIFY(loggedImportantError());
    }

    // V3: a busy game's choice waits, and is applied after a scan finds it idle.
    void waitingAppliedAfterScan()
    {
        const QByteArray stocked = stock(ver(310, 9, 1, 0));
        const QByteArray before = readFile(dlssPath());
        runPick(u"DLSS"_s, VersionChoice::specific(ver(310, 9, 1, 0)), scan(InstallState::Busy));
        QCOMPARE(readFile(dlssPath()), before);
        QVERIFY(m_controller->choices().isWaiting(key(), u"DLSS"_s));
        QCOMPARE(dlssRow(scan(InstallState::Busy)).status, u"Waiting until Steam has finished updating the game"_s);

        QList<ScannedGame> busy{scan(InstallState::Busy)};
        m_controller->afterScan(busy, *m_records);
        QCOMPARE(readFile(dlssPath()), before); // still updating

        QList<ScannedGame> games{scan()};
        m_controller->afterScan(games, *m_records);
        QCOMPARE(readFile(dlssPath()), stocked);
        QVERIFY(!m_controller->choices().isWaiting(key(), u"DLSS"_s));
        QCOMPARE(games.first().libraries.files.first().version, ver(310, 9, 1, 0)); // scanned again
    }

    // V8: after a scan, a game update's file becomes the original and the choice is applied again.
    void gameUpdateReappliedAfterScan()
    {
        const QByteArray stocked = stock(ver(310, 9, 1, 0));
        runPick(u"DLSS"_s, VersionChoice::latest(), scan());
        QCOMPARE(readFile(dlssPath()), stocked);

        QFile::remove(dlssPath());
        writeFile(dlssPath(), makePe(ver(310, 8, 0, 0)) + "update");
        const QByteArray update = readFile(dlssPath());
        QList<ScannedGame> games{scan()};
        m_controller->afterScan(games, *m_records);
        QCOMPARE(readFile(dlssPath()), stocked);
        const auto kept = m_controller->originals().find(key(), u"bin/nvngx_dlss.dll"_s);
        QCOMPARE(kept->version, ver(310, 8, 0, 0));
        QCOMPARE(readFile(m_controller->originals().filePath(*kept)), update);
        QCOMPARE(games.first().libraries.files.first().version, ver(310, 9, 1, 0));
    }

    // V9: an uninstalled game's data goes; an unreachable one keeps it.
    void uninstallRemovesData()
    {
        stock(ver(310, 9, 1, 0));
        runPick(u"DLSS"_s, VersionChoice::specific(ver(310, 9, 1, 0)), scan());
        QVERIFY(!m_controller->originals().forGame(key()).isEmpty());

        // The drive is gone (no library folder either): kept, also across a restart.
        const QString moved = m_dir->filePath(u"unmounted"_s);
        QVERIFY(QDir().rename(m_dir->filePath(u"steamapps"_s), moved));
        QList<ScannedGame> none;
        m_controller->afterScan(none, *m_records);
        makeController();
        m_controller->afterScan(none, *m_records);
        QVERIFY(!m_controller->originals().forGame(key()).isEmpty());
        QVERIFY(m_controller->choices().choice(key(), u"DLSS"_s).isLocked());

        // Back, then uninstalled: the library folder is there, the game's isn't.
        QVERIFY(QDir().rename(moved, m_dir->filePath(u"steamapps"_s)));
        QVERIFY(QDir(gameFolder()).removeRecursively());
        m_controller->afterScan(none, *m_records);
        QVERIFY(m_controller->originals().forGame(key()).isEmpty());
        QVERIFY(m_controller->choices().gameKeys().isEmpty());
    }

    // V10: a locked version stays in the store when it is pruned.
    void lockedVersionKept()
    {
        stock(ver(310, 6, 0, 0));
        stock(ver(310, 9, 1, 0));
        m_controller->choices().setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 6, 0, 0)));
        const auto inUse = m_controller->versionsInUse({scan()});
        QVERIFY(inUse.value(u"nvngx_dlss.dll"_s).contains(ver(310, 6, 0, 0)));
        LibraryStore store(m_controller->storeRoot());
        store.load();
        QVERIFY(store.prune(inUse).isEmpty());
        QVERIFY(!store.prune({}).isEmpty()); // without it, 310.6 would go
    }

    // V11: Restore all puts every original back.
    void restoreAll()
    {
        const QByteArray original = readFile(dlssPath());
        stock(ver(310, 9, 1, 0));
        runPick(u"DLSS"_s, VersionChoice::latest(), scan());
        QVERIFY(readFile(dlssPath()) != original);
        QCOMPARE(m_controller->gamesToRestore({scan()}), 1);

        QSignalSpy finished(m_controller.get(), &ChoiceController::finished);
        m_controller->restoreAll({scan()});
        QVERIFY(finished.wait(20000));
        QCOMPARE(readFile(dlssPath()), original);
        QCOMPARE(m_controller->gamesToRestore({scan()}), 0);
        QCOMPARE(m_controller->choices().choice(key(), u"DLSS"_s).kind, VersionChoice::Original);
    }

    // V6, V11: a game DLSS Updater changed counts for Restore all, and gets its
    // .dlsss original back; the .dlsss stays.
    void restoreAllUndoesDlssUpdater()
    {
        const QString backup = gameFolder() + u"/bin/nvngx_dlss.dlsss"_s;
        writeDll(backup, ver(310, 7, 128, 0));
        writeDll(dlssPath(), ver(310, 9, 1, 0)); // DLSS Updater's
        QCOMPARE(m_controller->gamesToRestore({scan()}), 1);

        QSignalSpy finished(m_controller.get(), &ChoiceController::finished);
        m_controller->restoreAll({scan()});
        QVERIFY(finished.wait(20000));
        QCOMPARE(readFile(dlssPath()), readFile(backup));
        QVERIFY(QFileInfo::exists(backup));
        QCOMPARE(m_controller->gamesToRestore({scan()}), 0);
    }

    // Spec 07: Upgrade games uses the same applier as picks, and a game
    // scanned again after a swap keeps its anti-cheat files.
    void applierAndRescan()
    {
        const QByteArray stocked = stock(ver(310, 9, 1, 0));
        ScannedGame game = scan();
        game.libraries.antiCheatFiles = {u"Easy Anti-Cheat"_s};
        ApplyResult result;
        m_controller->withApplier(m_records.get(), [&](ChoiceApplier &applier) { result = applier.apply(game, u"DLSS"_s); });
        QCOMPARE(result.status, ApplyResult::Done);
        QCOMPARE(readFile(dlssPath()), stocked); // the store as on disk, the controller's originals
        QVERIFY(m_controller->originals().find(key(), u"bin/nvngx_dlss.dll"_s));
        const ScannedGame again = m_controller->rescan(game);
        QCOMPARE(again.libraries.files.first().version, ver(310, 9, 1, 0));
        QCOMPARE(again.libraries.antiCheatFiles, QStringList{u"Easy Anti-Cheat"_s});
    }

    // Picks held while another task runs start with runQueued(), on the games as last scanned.
    void heldPicks()
    {
        const QByteArray stocked = stock(ver(310, 9, 1, 0));
        m_controller->pick(scan(), u"DLSS"_s, VersionChoice::specific(ver(310, 9, 1, 0)), true);
        QVERIFY(m_controller->hasQueued());
        QVERIFY(!m_controller->isRunning());
        QVERIFY(dlssRow(scan()).busy);
        QTest::qWait(50);
        QVERIFY(readFile(dlssPath()) != stocked);

        QSignalSpy finished(m_controller.get(), &ChoiceController::finished);
        m_controller->updateQueued({scan()});
        m_controller->runQueued();
        QVERIFY(finished.wait(20000));
        QCOMPARE(readFile(dlssPath()), stocked);
        QVERIFY(!dlssRow(scan()).busy);
    }
};

QTEST_GUILESS_MAIN(TestChoiceController)
#include "tst_choicecontroller.moc"
