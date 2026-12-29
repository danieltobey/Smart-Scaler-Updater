// Applying version choices to a game (spec 06 V1, V3, V8, V10, V11;
// verification 1-5). Fake game folders in a temporary folder only (CLAUDE.md
// rule 6); the library store holds synthetic DLLs standing in for vendor files.

#include "ChoiceApplier.h"
#include "GameChoices.h"
#include "LibraryRecords.h"
#include "LibraryScanner.h"
#include "LibraryStore.h"
#include "Log.h"
#include "Originals.h"
#include "Scan.h"
#include "TestSupport.h"

#include <QDateTime>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class TestChoiceApplier : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<LibraryStore> m_store;
    std::unique_ptr<Originals> m_originals;
    std::unique_ptr<GameChoices> m_choices;
    std::unique_ptr<LibraryRecords> m_records;
    std::unique_ptr<ChoiceApplier> m_applier;

    QString game() const { return m_dir.filePath(u"Game"_s); }

    // Adds a synthetic vendor file to the store, distinct per name and version.
    void stock(const QString &name, const Version &v, const QString &tag, bool inSet = false)
    {
        const QByteArray data = test::makePe(v) + name.toUtf8() + tag.toUtf8();
        const QString incoming = m_dir.filePath(u"incoming.dll"_s);
        test::writeFile(incoming, data);
        StoredLibrary e;
        e.name = name;
        e.version = v;
        e.size = data.size();
        e.repository = u"vendor/repo"_s;
        e.tag = tag;
        e.inSet = inSet;
        QString error;
        QVERIFY2(m_store->add(e, incoming, &error), qPrintable(error));
    }

    QByteArray storeFile(const QString &name, const Version &v) const
    {
        for (const StoredLibrary &e : m_store->entries()) {
            if (e.name == name && e.version == v)
                return readAll(m_store->filePath(e));
        }
        return {};
    }

    ScannedGame scan(InstallState state = InstallState::Installed) const
    {
        ScannedGame g;
        g.game.name = u"Game"_s;
        g.game.storeId = u"100"_s;
        g.game.folder = game();
        g.game.installState = state;
        g.libraries = LibraryScanner(Catalogue::builtIn(), nullptr).scan(game());
        return g;
    }

    QString key() const { return u"steam:100"_s; }

private Q_SLOTS:
    void init()
    {
        for (const QString &d : {u"Game"_s, u"store"_s, u"originals"_s})
            QDir(m_dir.filePath(d)).removeRecursively();
        QFile::remove(m_dir.filePath(u"choices.json"_s));
        m_store = std::make_unique<LibraryStore>(m_dir.filePath(u"store"_s));
        m_originals = std::make_unique<Originals>(m_dir.filePath(u"originals"_s));
        m_choices = std::make_unique<GameChoices>(m_dir.filePath(u"choices.json"_s));
        m_records = std::make_unique<LibraryRecords>();
        m_applier = std::make_unique<ChoiceApplier>(*m_store, *m_originals, *m_choices, m_records.get());

        // DLSS 310.7.128 (a build NVIDIA never published) and FSR SDK 2.x files.
        test::writeDll(game() + u"/bin/nvngx_dlss.dll"_s, ver(310, 7, 128, 0));
        test::writeDll(game() + u"/bin/amd_fidelityfx_upscaler_dx12.dll"_s, ver(4, 0, 3, 604));
        test::writeDll(game() + u"/bin/amd_fidelityfx_framegeneration_dx12.dll"_s, ver(4, 0, 0, 100));
        test::writeDll(game() + u"/bin/amd_fidelityfx_loader_dx12.dll"_s, ver(2, 0, 0, 1));

        stock(u"nvngx_dlss.dll"_s, ver(310, 6, 0, 0), u"c-6"_s);
        stock(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0), u"c-9"_s);
        stock(u"amd_fidelityfx_upscaler_dx12.dll"_s, ver(4, 1, 1, 2740), u"v2.3.0"_s, true);
        stock(u"amd_fidelityfx_framegeneration_dx12.dll"_s, ver(4, 0, 1, 200), u"v2.3.0"_s, true);
        stock(u"amd_fidelityfx_loader_dx12.dll"_s, ver(2, 3, 0, 1), u"v2.3.0"_s, true);
    }

    // V2/V3: Latest puts in the newest stored version and keeps the original.
    void latestInstallsNewest()
    {
        const QByteArray original = readAll(game() + u"/bin/nvngx_dlss.dll"_s);
        const ApplyResult r = m_applier->apply(scan(), u"DLSS"_s);
        QCOMPARE(r.status, ApplyResult::Done);
        QCOMPARE(r.changed, 1);
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));
        const auto kept = m_originals->find(key(), u"bin/nvngx_dlss.dll"_s);
        QVERIFY(kept);
        QCOMPARE(readAll(m_originals->filePath(*kept)), original);
        // SSU's own write is recorded, so the next scan doesn't take it for a game update.
        const LibraryRecord *record = m_records->find(game() + u"/bin/nvngx_dlss.dll"_s);
        QVERIFY(record && record->installedBySsu);
        QCOMPARE(record->version, ver(310, 9, 1, 0));
        // Applying again changes nothing.
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 0);
    }

    // Latest never goes below what the game ships itself.
    void latestKeepsNewerGameFile()
    {
        test::writeDll(game() + u"/bin/nvngx_dlss.dll"_s, ver(310, 10, 0, 0));
        const QByteArray before = readAll(game() + u"/bin/nvngx_dlss.dll"_s);
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 0);
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), before);
        QVERIFY(m_originals->forGame(key()).isEmpty());
    }

    // V3: a locked older version; one not downloaded asks for a download and changes nothing.
    void specificVersion()
    {
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 6, 0, 0)));
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).status, ApplyResult::Done);
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 6, 0, 0)));

        const QByteArray before = readAll(game() + u"/bin/nvngx_dlss.dll"_s);
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 5, 3, 0)));
        const ApplyResult r = m_applier->apply(scan(), u"DLSS"_s);
        QCOMPARE(r.status, ApplyResult::NeedsDownload);
        QCOMPARE(r.missing.size(), 1);
        QCOMPARE(r.missing.first().name, u"nvngx_dlss.dll"_s);
        QCOMPARE(r.missing.first().version, ver(310, 5, 3, 0));
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), before);
    }

    // Original (and a version equal to the original) puts the game's file back.
    void originalPutsBack()
    {
        const QByteArray original = readAll(game() + u"/bin/nvngx_dlss.dll"_s);
        QVERIFY(m_applier->apply(scan(), u"DLSS"_s).changed == 1);
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::original());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), original);
        QVERIFY(!m_records->find(game() + u"/bin/nvngx_dlss.dll"_s)->installedBySsu);

        QVERIFY(m_choices->choice(key(), u"DLSS"_s).isLocked());
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::latest());
        QVERIFY(m_applier->apply(scan(), u"DLSS"_s).changed == 1);
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 7, 128, 0)));
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).status, ApplyResult::Done);
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), original);
    }

    // V3, V6: DLSS Updater replaced the game's file and kept the game's own as
    // .dlsss. Original puts that back, before SSU ever changed the file, and
    // leaves the .dlsss alone; a locked version equal to it needs no download
    // (found on Daniel's copies, 2026-10-07).
    void originalFromDlssUpdaterBackup()
    {
        const QString dll = game() + u"/bin/nvngx_dlss.dll"_s;
        const QString backup = game() + u"/bin/nvngx_dlss.dlsss"_s;
        QVERIFY(QFile::rename(dll, backup));
        const QDateTime built(QDate(2025, 6, 12), QTime(10, 0), QTimeZone::UTC);
        {
            QFile f(backup);
            QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(built, QFileDevice::FileModificationTime));
        }
        const QByteArray original = readAll(backup);
        test::writeDll(dll, ver(310, 9, 1, 0)); // DLSS Updater's
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::original());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        QCOMPARE(readAll(dll), original);
        QCOMPARE(QFileInfo(dll).lastModified(QTimeZone::UTC), built);
        QCOMPARE(readAll(backup), original); // untouched
        QCOMPARE(m_originals->find(key(), u"bin/nvngx_dlss.dll"_s)->source, u"DLSS Updater backup"_s);
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 0); // already there

        test::writeDll(dll, ver(310, 9, 1, 0));
        m_originals->release(key());
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 7, 128, 0)));
        const ApplyResult r = m_applier->apply(scan(), u"DLSS"_s);
        QCOMPARE(r.status, ApplyResult::Done);
        QCOMPARE(readAll(dll), original);
    }

    // V1: FSR's set moves together under one selector, from one release.
    void fsrSetMovesTogether()
    {
        const ApplyResult r = m_applier->apply(scan(), u"FSR"_s);
        QCOMPARE(r.status, ApplyResult::Done);
        QCOMPARE(r.changed, 3);
        QCOMPARE(readAll(game() + u"/bin/amd_fidelityfx_loader_dx12.dll"_s),
                 storeFile(u"amd_fidelityfx_loader_dx12.dll"_s, ver(2, 3, 0, 1)));
        QCOMPARE(readAll(game() + u"/bin/amd_fidelityfx_framegeneration_dx12.dll"_s),
                 storeFile(u"amd_fidelityfx_framegeneration_dx12.dll"_s, ver(4, 0, 1, 200)));

        // A release not downloaded: the lead and its followers are asked for together.
        m_choices->setChoice(key(), u"FSR"_s, VersionChoice::specific(ver(4, 0, 2, 0)));
        const ApplyResult missing = m_applier->apply(scan(), u"FSR"_s);
        QCOMPARE(missing.status, ApplyResult::NeedsDownload);
        QCOMPARE(missing.missing.size(), 1);
        QCOMPARE(missing.missing.first().name, u"amd_fidelityfx_upscaler_dx12.dll"_s);
        QCOMPARE(QSet<QString>(missing.missing.first().followers.begin(), missing.missing.first().followers.end()),
                 (QSet<QString>{u"amd_fidelityfx_framegeneration_dx12.dll"_s, u"amd_fidelityfx_loader_dx12.dll"_s}));

        // Original puts all three back.
        m_choices->setChoice(key(), u"FSR"_s, VersionChoice::original());
        QCOMPARE(m_applier->apply(scan(), u"FSR"_s).changed, 3);
    }

    // V3: never while the launcher works on the game; the choice waits.
    void busyGameWaits()
    {
        const QByteArray before = readAll(game() + u"/bin/nvngx_dlss.dll"_s);
        QCOMPARE(m_applier->apply(scan(InstallState::Busy), u"DLSS"_s).status, ApplyResult::Waiting);
        QCOMPARE(m_applier->apply(scan(InstallState::UpdatePending), u"DLSS"_s).status, ApplyResult::Waiting);
        QVERIFY(m_choices->isWaiting(key(), u"DLSS"_s));
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), before);
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).status, ApplyResult::Done);
        QVERIFY(!m_choices->isWaiting(key(), u"DLSS"_s));
    }

    // spec 03 L5: one choice for every folder of the game.
    void everyFolder()
    {
        test::writeDll(game() + u"/other/nvngx_dlss.dll"_s, ver(310, 6, 0, 0));
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 2);
        const QByteArray newest = storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0));
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), newest);
        QCOMPARE(readAll(game() + u"/other/nvngx_dlss.dll"_s), newest);
    }

    // V8: a game update's file becomes the original, and the choice is applied again.
    void gameUpdateReapplies()
    {
        QVERIFY(m_applier->apply(scan(), u"DLSS"_s).changed == 1);
        const QString live = game() + u"/bin/nvngx_dlss.dll"_s;
        QFile::remove(live);
        test::writeFile(live, test::makePe(ver(310, 8, 0, 0)) + "update");
        const QByteArray update = readAll(live);

        QCOMPARE(m_applier->reapplyAfterGameUpdate(scan()), QStringList{u"DLSS"_s});
        QCOMPARE(readAll(live), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));
        const auto kept = m_originals->find(key(), u"bin/nvngx_dlss.dll"_s);
        QCOMPARE(kept->version, ver(310, 8, 0, 0));
        QCOMPARE(readAll(m_originals->filePath(*kept)), update);
        // Nothing changed since: nothing to do.
        QVERIFY(m_applier->reapplyAfterGameUpdate(scan()).isEmpty());
    }

    // V8a: a launcher puts the original back after SSU swapped it: the game
    // goes to Original, is marked and one Important line is logged, instead
    // of swapping again (which the launcher would undo at its next start).
    void filesPutBackLeaveOriginal()
    {
        static QStringList important;
        important.clear();
        const QtMessageHandler previous = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &text) {
            if (currentLogContext().important)
                important.append(text);
        });
        const auto restore = qScopeGuard([previous] { qInstallMessageHandler(previous); });

        const QString live = game() + u"/bin/nvngx_dlss.dll"_s;
        const QString loader = game() + u"/bin/amd_fidelityfx_loader_dx12.dll"_s;
        const QByteArray original = readAll(live);
        const QByteArray originalLoader = readAll(loader);
        QCOMPARE(m_applier->applyAll(scan()).changed, 4);
        // The launcher writes the original again, with a new file time; the
        // FSR files stay as SSU left them.
        QFile::remove(live);
        test::writeFile(live, original);
        QFile(live).setFileTime(QDateTime::currentDateTimeUtc().addSecs(60), QFileDevice::FileModificationTime);

        const QStringList applied = m_applier->reapplyAfterGameUpdate(scan());
        QVERIFY(applied.contains(u"DLSS"_s));
        QVERIFY(applied.contains(u"FSR"_s));
        QCOMPARE(readAll(live), original);
        QCOMPARE(readAll(loader), originalLoader); // every upscaler went back to Original
        QCOMPARE(m_choices->choice(key(), u"DLSS"_s).kind, VersionChoice::Original);
        QCOMPARE(m_choices->choice(key(), u"FSR"_s).kind, VersionChoice::Original);
        QVERIFY(m_choices->filesPutBack(key()));
        QCOMPARE(important.size(), 1);
        QVERIFY(important.first().startsWith(u"Left on Original: its launcher"_s));
        // Settled: the next scan finds nothing to do and logs nothing.
        QVERIFY(m_applier->reapplyAfterGameUpdate(scan()).isEmpty());
        QCOMPARE(important.size(), 1);

        // Picking Latest again works as usual.
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::latest());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        QVERIFY(readAll(live) != original);
    }

    // V8a: SSU's own Original and a real game update aren't a put-back.
    void ownRestoreIsNotPutBack()
    {
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::original());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::latest());
        QVERIFY(m_applier->reapplyAfterGameUpdate(scan()).isEmpty());
        QVERIFY(!m_choices->filesPutBack(key()));

        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        const QString live = game() + u"/bin/nvngx_dlss.dll"_s;
        QFile::remove(live);
        test::writeFile(live, test::makePe(ver(310, 8, 0, 0)) + "update");
        QCOMPARE(m_applier->reapplyAfterGameUpdate(scan()), QStringList{u"DLSS"_s});
        QVERIFY(!m_choices->filesPutBack(key()));
        QCOMPARE(m_choices->choice(key(), u"DLSS"_s).kind, VersionChoice::Latest);
    }

    // V11: every game back to its original files.
    void restoreAll()
    {
        const QByteArray dlss = readAll(game() + u"/bin/nvngx_dlss.dll"_s);
        const QByteArray loader = readAll(game() + u"/bin/amd_fidelityfx_loader_dx12.dll"_s);
        QCOMPARE(m_applier->applyAll(scan()).changed, 4);
        QCOMPARE(m_applier->restoreAllOriginals({scan()}), 1);
        QCOMPARE(readAll(game() + u"/bin/nvngx_dlss.dll"_s), dlss);
        QCOMPARE(readAll(game() + u"/bin/amd_fidelityfx_loader_dx12.dll"_s), loader);
        QCOMPARE(m_choices->choice(key(), u"FSR"_s).kind, VersionChoice::Original);
    }

    // Spec 07 U7: a development build on Latest is older than the release of
    // its own version, so that release replaces it; Original puts it back.
    void developmentBuildReplaced()
    {
        const QString dll = game() + u"/bin/nvngx_dlss.dll"_s;
        test::writeFile(dll, test::makeDevelopmentPe(ver(310, 9, 1, 0)));
        const QByteArray development = readAll(dll);
        const ScannedGame scanned = scan();
        QVERIFY(std::ranges::any_of(scanned.libraries.files, [](const LibraryFile &f) {
            return f.relativePath == u"bin/nvngx_dlss.dll"_s && f.developmentBuild;
        }));

        // Read-only first: what would change, and nothing changed.
        const QStringList planned = m_applier->wouldChange(scan(), u"DLSS"_s);
        QCOMPARE(planned, QStringList{u"nvngx_dlss.dll 310.9.1 (development build) → 310.9.1"_s});
        QCOMPARE(readAll(dll), development);
        QVERIFY(m_originals->forGame(key()).isEmpty());

        const ApplyResult r = m_applier->apply(scan(), u"DLSS"_s);
        QCOMPARE(r.status, ApplyResult::Done);
        QCOMPARE(r.changes, planned);
        QCOMPARE(readAll(dll), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));
        // The kept original is the development build: Latest stays on the release.
        QVERIFY(m_applier->wouldChange(scan(), u"DLSS"_s).isEmpty());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 0);
        QCOMPARE(readAll(dll), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));

        // Original puts the development build back, as the game shipped it.
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::original());
        QCOMPARE(m_applier->wouldChange(scan(), u"DLSS"_s), QStringList{u"nvngx_dlss.dll 310.9.1 → 310.9.1 (original)"_s});
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 1);
        QCOMPARE(readAll(dll), development);
        QVERIFY(m_applier->wouldChange(scan(), u"DLSS"_s).isEmpty());
    }

    // A development build newer than anything stored stays (never below the game's own).
    void developmentBuildNewerThanStore()
    {
        const QString dll = game() + u"/bin/nvngx_dlss.dll"_s;
        test::writeFile(dll, test::makeDevelopmentPe(ver(310, 10, 0, 0)));
        const QByteArray development = readAll(dll);
        QVERIFY(m_applier->wouldChange(scan(), u"DLSS"_s).isEmpty());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changed, 0);
        QCOMPARE(readAll(dll), development);
    }

    // wouldChange agrees with apply and never writes.
    void wouldChangeReadsOnly()
    {
        const QString dll = game() + u"/bin/nvngx_dlss.dll"_s;
        const QByteArray before = readAll(dll);
        const QStringList planned = m_applier->wouldChange(scan(), u"DLSS"_s);
        QCOMPARE(planned, QStringList{u"nvngx_dlss.dll 310.7.128 → 310.9.1"_s});
        QCOMPARE(readAll(dll), before);
        QVERIFY(m_originals->forGame(key()).isEmpty());
        QCOMPARE(m_applier->apply(scan(), u"DLSS"_s).changes, planned);
        QVERIFY(m_applier->wouldChange(scan(), u"DLSS"_s).isEmpty());
        // A locked version that isn't stored needs a download first: nothing to say.
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 5, 3, 0)));
        QVERIFY(m_applier->wouldChange(scan(), u"DLSS"_s).isEmpty());
        // FSR's set: three files.
        QCOMPARE(m_applier->wouldChange(scan(), u"FSR"_s).size(), 3);
    }

    // V10: locked versions and their release's paired files stay in the store.
    void versionsInUse()
    {
        m_choices->setChoice(key(), u"DLSS"_s, VersionChoice::specific(ver(310, 6, 0, 0)));
        m_choices->setChoice(key(), u"FSR"_s, VersionChoice::specific(ver(4, 1, 1, 2740)));
        const auto inUse = m_applier->versionsInUse({scan()});
        QVERIFY(inUse.value(u"nvngx_dlss.dll"_s).contains(ver(310, 6, 0, 0)));
        QVERIFY(inUse.value(u"nvngx_dlss.dll"_s).contains(ver(310, 7, 128, 0)));
        QVERIFY(inUse.value(u"amd_fidelityfx_loader_dx12.dll"_s).contains(ver(2, 3, 0, 1)));
        QVERIFY(inUse.value(u"amd_fidelityfx_framegeneration_dx12.dll"_s).contains(ver(4, 0, 1, 200)));
    }
};

QTEST_GUILESS_MAIN(TestChoiceApplier)
#include "tst_choiceapplier.moc"
