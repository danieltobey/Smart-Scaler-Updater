// The Upgrade games task (spec 07 U1, U2, U4-U7, U9, U10; verification 1, 2,
// 3's skip half, 5, 6, 7). Fake game folders in a temporary folder only
// (CLAUDE.md rule 6); the library store holds synthetic DLLs standing in for
// vendor files, plus NVIDIA's real release and development builds of DLSS FG
// 310.9.1 when tests/fetch-real-dlls.sh has copied them.

#include "ChoiceApplier.h"
#include "GameChoices.h"
#include "GameUpgrader.h"
#include "LibraryRecords.h"
#include "LibraryScanner.h"
#include "LibraryStore.h"
#include "Log.h"
#include "Originals.h"
#include "Scan.h"
#include "TestSupport.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Messages logged while a test runs, with their structured fields.
struct Logged {
    QtMsgType type;
    QString text;
    QString game;
    bool important;
};
QList<Logged> g_log;
QtMessageHandler g_previous = nullptr;

void capture(QtMsgType type, const QMessageLogContext &, const QString &text)
{
    const LogContext &context = currentLogContext();
    g_log.append({type, text, context.game, context.important});
}

QStringList infoFor(const QString &game)
{
    QStringList lines;
    for (const Logged &l : std::as_const(g_log)) {
        if (l.type == QtInfoMsg && l.game == game)
            lines.append(l.text);
    }
    return lines;
}

qsizetype count(const QStringList &lines, const QString &part)
{
    return std::ranges::count_if(lines, [&](const QString &l) { return l.contains(part); });
}

} // namespace

class TestGameUpgrader : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<LibraryStore> m_store;
    std::unique_ptr<Originals> m_originals;
    std::unique_ptr<GameChoices> m_choices;
    std::unique_ptr<LibraryRecords> m_records;
    std::unique_ptr<ChoiceApplier> m_applier;
    std::unique_ptr<GameUpgrader> m_upgrader;
    QHash<QString, QStringList> m_antiCheats; // game name -> anti-cheats

    QString folder(const QString &name) const { return m_dir.filePath(u"games/"_s + name); }

    // Adds a synthetic vendor file to the store, distinct per name and version.
    void stock(const QString &name, const Version &v, const QString &tag)
    {
        stockFile(name, v, tag, test::makePe(v) + name.toUtf8() + tag.toUtf8());
    }
    void stockFile(const QString &name, const Version &v, const QString &tag, const QByteArray &data)
    {
        const QString incoming = m_dir.filePath(u"incoming.dll"_s);
        test::writeFile(incoming, data);
        StoredLibrary e;
        e.name = name;
        e.version = v;
        e.size = data.size();
        e.repository = u"vendor/repo"_s;
        e.tag = tag;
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

    ScannedGame scan(const QString &name, const QString &id, InstallState state = InstallState::Installed,
                     Launcher launcher = Launcher::Steam) const
    {
        ScannedGame g;
        g.game.name = name;
        g.game.launcher = launcher;
        g.game.store = launcher == Launcher::Heroic ? u"Epic"_s : QString();
        g.game.storeId = id;
        g.game.folder = folder(name);
        g.game.installState = state;
        g.libraries = LibraryScanner(Catalogue::builtIn(), nullptr).scan(g.game.folder);
        return g;
    }

    UpgradeContext context() const
    {
        UpgradeContext c;
        c.antiCheats = [this](const ScannedGame &g) { return m_antiCheats.value(g.game.name); };
        return c;
    }

private Q_SLOTS:
    void init()
    {
        QDir(m_dir.filePath(u"games"_s)).removeRecursively();
        for (const QString &d : {u"store"_s, u"originals"_s})
            QDir(m_dir.filePath(d)).removeRecursively();
        QFile::remove(m_dir.filePath(u"choices.json"_s));
        m_store = std::make_unique<LibraryStore>(m_dir.filePath(u"store"_s));
        m_originals = std::make_unique<Originals>(m_dir.filePath(u"originals"_s));
        m_choices = std::make_unique<GameChoices>(m_dir.filePath(u"choices.json"_s));
        m_records = std::make_unique<LibraryRecords>();
        m_applier = std::make_unique<ChoiceApplier>(*m_store, *m_originals, *m_choices, m_records.get());
        m_upgrader = std::make_unique<GameUpgrader>(*m_applier, *m_choices, *m_originals);
        m_antiCheats.clear();

        stock(u"nvngx_dlss.dll"_s, ver(310, 6, 0, 0), u"v310.6.0"_s);
        stock(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0), u"v310.9.1"_s);
        stock(u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0), u"v310.9.1"_s);
        stock(u"libxess.dll"_s, ver(2, 0, 2, 68), u"v3.0.2"_s);

        g_log.clear();
        g_previous = qInstallMessageHandler(capture);
    }

    void cleanup()
    {
        qInstallMessageHandler(g_previous);
        // Folders made read-only by a test must be removable again.
        QFile::setPermissions(folder(u"Broken"_s) + u"/bin"_s, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    // Verification 1 and 7: Latest moves to the newest stored version; locked
    // and Original are left alone; never below the game's own version;
    // Streamline untouched; one log line per file with the game as source.
    void upgradesLatest()
    {
        test::writeDll(folder(u"Alpha"_s) + u"/bin/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"Alpha"_s) + u"/bin/libxess.dll"_s, ver(1, 3, 0, 0));
        test::writeDll(folder(u"Alpha"_s) + u"/bin/sl.interposer.dll"_s, ver(2, 7, 0, 0));
        test::writeDll(folder(u"Alpha"_s) + u"/bin/sl.dlss.dll"_s, ver(2, 7, 0, 0));
        test::writeDll(folder(u"Bravo"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"Bravo"_s) + u"/libxess.dll"_s, ver(1, 3, 0, 0));
        test::writeDll(folder(u"Charlie"_s) + u"/nvngx_dlss.dll"_s, ver(310, 10, 0, 0));
        test::writeDll(folder(u"Delta"_s) + u"/readme.dll"_s, ver(1, 0, 0, 0)); // no upscaler
        m_choices->setChoice(u"steam:2"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 6, 0, 0)));
        m_choices->setChoice(u"steam:2"_s, u"XeSS"_s, VersionChoice::original());
        const QByteArray streamline = readAll(folder(u"Alpha"_s) + u"/bin/sl.interposer.dll"_s);
        const QByteArray bravo = readAll(folder(u"Bravo"_s) + u"/nvngx_dlss.dll"_s);
        const QByteArray charlie = readAll(folder(u"Charlie"_s) + u"/nvngx_dlss.dll"_s);
        const QStringList alphaFiles = QDir(folder(u"Alpha"_s) + u"/bin"_s).entryList(QDir::Files);

        const QList<ScannedGame> games{scan(u"Alpha"_s, u"1"_s), scan(u"Bravo"_s, u"2"_s),
                                       scan(u"Charlie"_s, u"3"_s), scan(u"Delta"_s, u"4"_s)};
        QVERIFY(m_upgrader->upgradeAvailable(games[0], context()));
        QVERIFY(!m_upgrader->upgradeAvailable(games[1], context()));
        QVERIFY(!m_upgrader->upgradeAvailable(games[2], context()));
        QVERIFY(!m_upgrader->upgradeAvailable(games[3], context()));
        QVERIFY(m_originals->games().isEmpty()); // upgradeAvailable reads only

        QList<std::pair<int, int>> progress;
        const QList<GameUpgradeResult> results =
            m_upgrader->upgradeAll(games, context(), [&](int done, int total) { progress.append({done, total}); });
        QCOMPARE(progress, (QList<std::pair<int, int>>{{1, 4}, {2, 4}, {3, 4}, {4, 4}}));
        QCOMPARE(results.size(), 4);
        QCOMPARE(results[0].outcome, GameUpgradeResult::Upgraded);
        QCOMPARE(results[0].gameKey, u"steam:1"_s);
        QCOMPARE(results[0].folder, folder(u"Alpha"_s));
        QCOMPARE(results[0].changes,
                 (QStringList{u"nvngx_dlss.dll 310.2.0 → 310.9.1"_s, u"libxess.dll 1.3.0 → 2.0.2"_s}));
        QCOMPARE(readAll(folder(u"Alpha"_s) + u"/bin/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));
        QCOMPARE(readAll(folder(u"Alpha"_s) + u"/bin/libxess.dll"_s), storeFile(u"libxess.dll"_s, ver(2, 0, 2, 68)));
        // U9: Streamline is never touched, and nothing else appears in the folder.
        QCOMPARE(readAll(folder(u"Alpha"_s) + u"/bin/sl.interposer.dll"_s), streamline);
        QCOMPARE(QDir(folder(u"Alpha"_s) + u"/bin"_s).entryList(QDir::Files), alphaFiles);
        // Locked and Original: left alone.
        QCOMPARE(results[1].outcome, GameUpgradeResult::UpToDate);
        QCOMPARE(readAll(folder(u"Bravo"_s) + u"/nvngx_dlss.dll"_s), bravo);
        QCOMPARE(m_choices->choice(u"steam:2"_s, u"DLSS"_s), VersionChoice::specific(ver(310, 6, 0, 0)));
        // Never below the game's own version.
        QCOMPARE(results[2].outcome, GameUpgradeResult::UpToDate);
        QCOMPARE(readAll(folder(u"Charlie"_s) + u"/nvngx_dlss.dll"_s), charlie);
        QCOMPARE(results[3].outcome, GameUpgradeResult::UpToDate);
        QCOMPARE(upgradeSummaryText(results), u"Upgraded 1 game (2 files)"_s);

        // U10: one info line per file, with the game as source.
        const QStringList alpha = infoFor(u"Alpha"_s);
        QCOMPARE(count(alpha, u"bin/nvngx_dlss.dll 310.2.0 → 310.9.1"_s), 1);
        QCOMPARE(count(alpha, u"bin/libxess.dll 1.3.0 → 2.0.2"_s), 1);
        QCOMPARE(alpha.size(), 2);
        QVERIFY(infoFor(u"Bravo"_s).isEmpty());

        // Next pass: nothing to do.
        QList<ScannedGame> again;
        for (const ScannedGame &g : games)
            again.append(scan(g.game.name, g.game.storeId));
        QVERIFY(!m_upgrader->upgradeAvailable(again[0], context()));
        const QList<GameUpgradeResult> second = m_upgrader->upgradeAll(again, context());
        for (const GameUpgradeResult &r : second)
            QCOMPARE(r.outcome, GameUpgradeResult::UpToDate);
        QCOMPARE(upgradeSummaryText(second), u"All games are up to date"_s);
    }

    // upgradeAvailable runs on the GUI thread, also on the saved last scan:
    // it reads no game folder, only the scan and the indexes.
    void upgradeAvailableReadsNoFiles()
    {
        test::writeDll(folder(u"Quebec"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        test::writeFile(folder(u"Quebec"_s) + u"/nvngx_dlssg.dll"_s, test::makeDevelopmentPe(ver(310, 9, 1, 0)));
        const ScannedGame quebec = scan(u"Quebec"_s, u"17"_s);
        QVERIFY(QDir(folder(u"Quebec"_s)).removeRecursively()); // e.g. a drive not mounted
        QVERIFY(m_upgrader->upgradeAvailable(quebec, context()));
        m_choices->setChoice(u"steam:17"_s, u"DLSS"_s, VersionChoice::original());
        QVERIFY(m_upgrader->upgradeAvailable(quebec, context())); // the development build
        m_choices->setChoice(u"steam:17"_s, u"DLSS FG"_s, VersionChoice::original());
        QVERIFY(!m_upgrader->upgradeAvailable(quebec, context()));
        QVERIFY(m_originals->games().isEmpty());
    }

    // Verification 2: a development build on Latest is replaced by the release
    // build of the same version; on Original it stays.
    void developmentBuilds()
    {
        test::writeFile(folder(u"Echo"_s) + u"/nvngx_dlssg.dll"_s, test::makeDevelopmentPe(ver(310, 9, 1, 0)));
        test::writeFile(folder(u"Foxtrot"_s) + u"/nvngx_dlssg.dll"_s, test::makeDevelopmentPe(ver(310, 9, 1, 0)));
        const QByteArray development = readAll(folder(u"Foxtrot"_s) + u"/nvngx_dlssg.dll"_s);
        m_choices->setChoice(u"steam:6"_s, u"DLSS FG"_s, VersionChoice::original());

        const ScannedGame echo = scan(u"Echo"_s, u"5"_s);
        QVERIFY(echo.libraries.files.first().developmentBuild);
        QVERIFY(m_upgrader->upgradeAvailable(echo, context()));
        const GameUpgradeResult r = m_upgrader->upgrade(echo, context());
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QCOMPARE(r.changes, QStringList{u"nvngx_dlssg.dll 310.9.1 (development build) → 310.9.1"_s});
        QCOMPARE(readAll(folder(u"Echo"_s) + u"/nvngx_dlssg.dll"_s), storeFile(u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0)));
        QVERIFY(!scan(u"Echo"_s, u"5"_s).libraries.files.first().developmentBuild);
        QCOMPARE(m_upgrader->upgrade(scan(u"Echo"_s, u"5"_s), context()).outcome, GameUpgradeResult::UpToDate);

        const ScannedGame foxtrot = scan(u"Foxtrot"_s, u"6"_s);
        QVERIFY(!m_upgrader->upgradeAvailable(foxtrot, context()));
        QCOMPARE(m_upgrader->upgrade(foxtrot, context()).outcome, GameUpgradeResult::UpToDate);
        QCOMPARE(readAll(folder(u"Foxtrot"_s) + u"/nvngx_dlssg.dll"_s), development);
    }

    // Verification 2 with NVIDIA's own files: Darktide's development build of
    // DLSS FG 310.9.1 becomes the release build from NVIDIA's repository.
    void realDevelopmentBuild()
    {
        const QString real = test::fixturesDir() + u"/real-dlls/"_s;
        if (!QFile::exists(real + u"dlssg-310.9.1-dev.dll"_s) || !QFile::exists(real + u"dlssg-310.9.1-rel.dll"_s))
            QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh");
        QDir(m_dir.filePath(u"store"_s)).removeRecursively();
        m_store = std::make_unique<LibraryStore>(m_dir.filePath(u"store"_s));
        m_applier = std::make_unique<ChoiceApplier>(*m_store, *m_originals, *m_choices, m_records.get());
        m_upgrader = std::make_unique<GameUpgrader>(*m_applier, *m_choices, *m_originals);
        const QByteArray release = readAll(real + u"dlssg-310.9.1-rel.dll"_s);
        stockFile(u"nvngx_dlssg.dll"_s, ver(310, 9, 1, 0), u"v310.9.1"_s, release);
        test::writeFile(folder(u"Darktide"_s) + u"/binaries/nvngx_dlssg.dll"_s, readAll(real + u"dlssg-310.9.1-dev.dll"_s));

        const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Darktide"_s, u"1361210"_s), context());
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QCOMPARE(r.changes, QStringList{u"nvngx_dlssg.dll 310.9.1 (development build) → 310.9.1"_s});
        QCOMPARE(readAll(folder(u"Darktide"_s) + u"/binaries/nvngx_dlssg.dll"_s), release);
    }

    // Spec 06 V8a: a game whose launcher put its files back shows "Skipped:
    // launcher puts files back" while no selector is on Latest.
    void filesPutBackStatus()
    {
        test::writeDll(folder(u"Golf"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        QVERIFY(!m_upgrader->skipsForFilesPutBack(scan(u"Golf"_s, u"7"_s)));
        m_choices->setFilesPutBack(u"steam:7"_s, true);
        QVERIFY(!m_upgrader->skipsForFilesPutBack(scan(u"Golf"_s, u"7"_s))); // still on Latest
        m_choices->setChoice(u"steam:7"_s, u"DLSS"_s, VersionChoice::original());
        QVERIFY(m_upgrader->skipsForFilesPutBack(scan(u"Golf"_s, u"7"_s)));
        QVERIFY(!m_upgrader->upgradeAvailable(scan(u"Golf"_s, u"7"_s), context()));
    }

    // Verification 3 (skip half): an untouched anti-cheat game is left on
    // Original, logged once; picking Latest upgrades it from then on.
    void antiCheatSkipped()
    {
        test::writeDll(folder(u"Golf"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        const QByteArray before = readAll(folder(u"Golf"_s) + u"/nvngx_dlss.dll"_s);
        m_antiCheats.insert(u"Golf"_s, {u"Easy Anti-Cheat"_s});

        QVERIFY(!m_upgrader->upgradeAvailable(scan(u"Golf"_s, u"7"_s), context()));
        QVERIFY(m_upgrader->skipsForAntiCheat(scan(u"Golf"_s, u"7"_s), context()));
        for (int pass = 0; pass < 2; ++pass) {
            const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Golf"_s, u"7"_s), context());
            QCOMPARE(r.outcome, GameUpgradeResult::SkippedAntiCheat);
            QCOMPARE(r.antiCheats, QStringList{u"Easy Anti-Cheat"_s});
            QVERIFY(!r.keptUpgrading);
            QCOMPARE(readAll(folder(u"Golf"_s) + u"/nvngx_dlss.dll"_s), before);
        }
        QCOMPARE(m_choices->choice(u"steam:7"_s, u"DLSS"_s), VersionChoice::original());
        QCOMPARE(m_choices->knownAntiCheats(u"steam:7"_s), QStringList{u"Easy Anti-Cheat"_s});
        QVERIFY(m_originals->games().isEmpty()); // nothing was written
        // Logged once, not at every pass.
        QCOMPARE(infoFor(u"Golf"_s), QStringList{u"Left on Original: Easy Anti-Cheat. Upgrading may stop the game "
                                                 "working online or get the account banned. Pick Latest in the "
                                                 "game's panel to upgrade it"_s});
        QCOMPARE(upgradeSummaryText({m_upgrader->upgrade(scan(u"Golf"_s, u"7"_s), context())}),
                 u"All games are up to date"_s);
        QVERIFY(m_upgrader->skipsForAntiCheat(scan(u"Golf"_s, u"7"_s), context()));

        // A pick in the panel always acts (spec 06's path knows nothing of anti-cheat).
        m_choices->setChoice(u"steam:7"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 6, 0, 0)));
        QCOMPARE(m_applier->apply(scan(u"Golf"_s, u"7"_s), u"DLSS"_s).changed, 1);
        QCOMPARE(readAll(folder(u"Golf"_s) + u"/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 6, 0, 0)));
        QCOMPARE(m_upgrader->upgrade(scan(u"Golf"_s, u"7"_s), context()).outcome, GameUpgradeResult::SkippedAntiCheat);

        // Latest picked by the user: upgraded like any other game from then on.
        m_choices->setChoice(u"steam:7"_s, u"DLSS"_s, VersionChoice::latest());
        QVERIFY(!m_upgrader->skipsForAntiCheat(scan(u"Golf"_s, u"7"_s), context()));
        QVERIFY(m_upgrader->upgradeAvailable(scan(u"Golf"_s, u"7"_s), context()));
        const GameUpgradeResult latest = m_upgrader->upgrade(scan(u"Golf"_s, u"7"_s), context());
        QCOMPARE(latest.outcome, GameUpgradeResult::Upgraded);
        QVERIFY(!latest.keptUpgrading);
        QCOMPARE(readAll(folder(u"Golf"_s) + u"/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));
        QCOMPARE(m_choices->choice(u"steam:7"_s, u"DLSS"_s), VersionChoice::latest());
    }

    // Verification 3: a game SSU already upgraded when its anti-cheat is first
    // found stays on Latest and keeps being upgraded; picking Original stops it.
    void antiCheatAlreadyUpgradedBySsu()
    {
        test::writeDll(folder(u"Hotel"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        QCOMPARE(m_upgrader->upgrade(scan(u"Hotel"_s, u"8"_s), context()).outcome, GameUpgradeResult::Upgraded);
        stock(u"nvngx_dlss.dll"_s, ver(310, 10, 0, 0), u"v310.10.0"_s);
        m_antiCheats.insert(u"Hotel"_s, {u"BattlEye"_s, u"Easy Anti-Cheat"_s});
        g_log.clear();

        QVERIFY(m_upgrader->upgradeAvailable(scan(u"Hotel"_s, u"8"_s), context()));
        const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Hotel"_s, u"8"_s), context());
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QVERIFY(r.keptUpgrading);
        QCOMPARE(m_choices->choice(u"steam:8"_s, u"DLSS"_s), VersionChoice::latest());
        QCOMPARE(m_choices->knownAntiCheats(u"steam:8"_s), (QStringList{u"BattlEye"_s, u"Easy Anti-Cheat"_s}));
        QCOMPARE(readAll(folder(u"Hotel"_s) + u"/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 10, 0, 0)));
        const QStringList log = infoFor(u"Hotel"_s);
        QCOMPARE(count(log, u"Kept upgrading: it was already upgraded when BattlEye and Easy Anti-Cheat were found"_s), 1);

        // Once only: the next pass upgrades without saying so again.
        const GameUpgradeResult next = m_upgrader->upgrade(scan(u"Hotel"_s, u"8"_s), context());
        QCOMPARE(next.outcome, GameUpgradeResult::UpToDate);
        QVERIFY(!next.keptUpgrading);
        QCOMPARE(count(infoFor(u"Hotel"_s), u"Kept upgrading"_s), 1);

        // Original picked by the user: left alone from then on.
        m_choices->setChoice(u"steam:8"_s, u"DLSS"_s, VersionChoice::original());
        QCOMPARE(m_upgrader->upgrade(scan(u"Hotel"_s, u"8"_s), context()).outcome, GameUpgradeResult::SkippedAntiCheat);
        QVERIFY(m_upgrader->skipsForAntiCheat(scan(u"Hotel"_s, u"8"_s), context()));
    }

    // Verification 3: the same when DLSS Updater upgraded the game (its backup
    // of the game's own file sits beside it).
    void antiCheatAlreadyUpgradedByDlssUpdater()
    {
        test::writeDll(folder(u"India"_s) + u"/nvngx_dlss.dlsss"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"India"_s) + u"/nvngx_dlss.dll"_s, ver(310, 9, 1, 0)); // DLSS Updater's
        const QByteArray updaters = readAll(folder(u"India"_s) + u"/nvngx_dlss.dll"_s);
        m_antiCheats.insert(u"India"_s, {u"nProtect GameGuard"_s});

        // Nothing newer stored: up to date, and DLSS Updater's file stays
        // (Latest never puts the older backup back).
        GameUpgradeResult r = m_upgrader->upgrade(scan(u"India"_s, u"9"_s), context());
        QCOMPARE(r.outcome, GameUpgradeResult::UpToDate);
        QVERIFY(r.keptUpgrading);
        QCOMPARE(m_choices->choice(u"steam:9"_s, u"DLSS"_s), VersionChoice::latest());
        QCOMPARE(readAll(folder(u"India"_s) + u"/nvngx_dlss.dll"_s), updaters);
        QCOMPARE(count(infoFor(u"India"_s), u"Kept upgrading: it was already upgraded when nProtect GameGuard was found"_s), 1);

        stock(u"nvngx_dlss.dll"_s, ver(310, 10, 0, 0), u"v310.10.0"_s);
        r = m_upgrader->upgrade(scan(u"India"_s, u"9"_s), context());
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QCOMPARE(readAll(folder(u"India"_s) + u"/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 10, 0, 0)));
        // The game's own file was kept as the original (the .dlsss).
        QCOMPARE(m_originals->find(u"steam:9"_s, u"nvngx_dlss.dll"_s)->version, ver(310, 2, 0, 0));
    }

    // An anti-cheat game still on its originals is left on Original, also when
    // DLSS Updater's backup matches the game's file.
    void antiCheatUntouchedWithBackup()
    {
        test::writeDll(folder(u"Juliet"_s) + u"/nvngx_dlss.dlsss"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"Juliet"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        m_antiCheats.insert(u"Juliet"_s, {u"anti-cheat"_s});
        const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Juliet"_s, u"10"_s), context());
        QCOMPARE(r.outcome, GameUpgradeResult::SkippedAntiCheat);
        QCOMPARE(m_choices->choice(u"steam:10"_s, u"DLSS"_s), VersionChoice::original());
    }

    // Verification 5: without an NVIDIA card DLSS, DLSS FG and DLSS RR are
    // left alone (and said so once); with no readable card nothing is skipped.
    void gpuAware()
    {
        test::writeDll(folder(u"Kilo"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"Kilo"_s) + u"/nvngx_dlssg.dll"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"Kilo"_s) + u"/libxess.dll"_s, ver(1, 3, 0, 0));
        const QByteArray dlss = readAll(folder(u"Kilo"_s) + u"/nvngx_dlss.dll"_s);
        UpgradeContext amd = context();
        amd.gpus.amd = true;

        QVERIFY(m_upgrader->upgradeAvailable(scan(u"Kilo"_s, u"11"_s), amd)); // XeSS
        GameUpgradeResult r = m_upgrader->upgrade(scan(u"Kilo"_s, u"11"_s), amd);
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QCOMPARE(r.skippedSelectors, (QStringList{u"DLSS"_s, u"DLSS FG"_s}));
        QCOMPARE(r.changes, QStringList{u"libxess.dll 1.3.0 → 2.0.2"_s});
        QCOMPARE(readAll(folder(u"Kilo"_s) + u"/nvngx_dlss.dll"_s), dlss);
        QVERIFY(!m_upgrader->upgradeAvailable(scan(u"Kilo"_s, u"11"_s), amd));
        r = m_upgrader->upgrade(scan(u"Kilo"_s, u"11"_s), amd);
        QCOMPARE(r.outcome, GameUpgradeResult::UpToDate);
        QCOMPARE(r.skippedSelectors, (QStringList{u"DLSS"_s, u"DLSS FG"_s}));
        QCOMPARE(count(infoFor(u"Kilo"_s), u"DLSS and DLSS FG not upgraded: no NVIDIA graphics card"_s), 1);
        QCOMPARE(m_choices->loggedSkips(u"steam:11"_s), QStringList{u"no NVIDIA"_s});

        // No readable card: nothing skipped (and the skip is forgotten).
        QVERIFY(m_upgrader->upgradeAvailable(scan(u"Kilo"_s, u"11"_s), context()));
        r = m_upgrader->upgrade(scan(u"Kilo"_s, u"11"_s), context());
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QVERIFY(r.skippedSelectors.isEmpty());
        QCOMPARE(r.changes.size(), 2);
        QVERIFY(m_choices->loggedSkips(u"steam:11"_s).isEmpty());
    }

    void nvidiaCard()
    {
        test::writeDll(folder(u"Lima"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        UpgradeContext both = context();
        both.gpus.nvidia = true;
        both.gpus.amd = true;
        const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Lima"_s, u"12"_s), both);
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QVERIFY(r.skippedSelectors.isEmpty());
    }

    // Verification 6: a running Steam game and one being installed wait; one
    // with an update pending goes ahead; other launchers aren't checked.
    void waitsWhileRunning()
    {
        test::writeDll(folder(u"Mike"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        const QByteArray before = readAll(folder(u"Mike"_s) + u"/nvngx_dlss.dll"_s);
        UpgradeContext running = context();
        running.steamRunning = {u"13"_s};

        QVERIFY(!m_upgrader->upgradeAvailable(scan(u"Mike"_s, u"13"_s), running));
        for (int pass = 0; pass < 2; ++pass) {
            const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Mike"_s, u"13"_s), running);
            QCOMPARE(r.outcome, GameUpgradeResult::Waiting);
            QCOMPARE(readAll(folder(u"Mike"_s) + u"/nvngx_dlss.dll"_s), before);
        }
        QCOMPARE(count(infoFor(u"Mike"_s), u"Waiting until the game closes"_s), 1);
        QVERIFY(!m_choices->isWaiting(u"steam:13"_s, u"DLSS"_s)); // nothing saved for picks to apply

        // Another app sharing the folder is running.
        ScannedGame shared = scan(u"Mike"_s, u"99"_s);
        shared.game.sharedStoreIds = {u"13"_s};
        QCOMPARE(m_upgrader->upgrade(shared, running).outcome, GameUpgradeResult::Waiting);

        // Being installed or updated: waits.
        QCOMPARE(m_upgrader->upgrade(scan(u"Mike"_s, u"13"_s, InstallState::Busy), context()).outcome,
                 GameUpgradeResult::Waiting);
        QVERIFY(!m_upgrader->upgradeAvailable(scan(u"Mike"_s, u"13"_s, InstallState::Busy), context()));
        QCOMPARE(upgradeSummaryText({m_upgrader->upgrade(scan(u"Mike"_s, u"13"_s, InstallState::Busy), context())}),
                 u"No games upgraded; 1 waits until it closes"_s);

        // Closed, with an update pending: upgraded.
        QVERIFY(m_upgrader->upgradeAvailable(scan(u"Mike"_s, u"13"_s, InstallState::UpdatePending), context()));
        const GameUpgradeResult r = m_upgrader->upgrade(scan(u"Mike"_s, u"13"_s, InstallState::UpdatePending), context());
        QCOMPARE(r.outcome, GameUpgradeResult::Upgraded);
        QCOMPARE(readAll(folder(u"Mike"_s) + u"/nvngx_dlss.dll"_s), storeFile(u"nvngx_dlss.dll"_s, ver(310, 9, 1, 0)));
        QVERIFY(m_choices->loggedSkips(u"steam:13"_s).isEmpty());

        // Non-Steam shortcuts are in Steam's log too, by their shortcut ID.
        test::writeDll(folder(u"Papa"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        UpgradeContext shortcut = context();
        shortcut.steamRunning = {u"3000000000"_s};
        const ScannedGame papa = scan(u"Papa"_s, u"3000000000"_s, InstallState::Installed, Launcher::SteamShortcut);
        QCOMPARE(m_upgrader->upgrade(papa, shortcut).outcome, GameUpgradeResult::Waiting);
        QCOMPARE(m_upgrader->upgrade(papa, context()).outcome, GameUpgradeResult::Upgraded);

        // Steam's running list says nothing about games of other launchers.
        test::writeDll(folder(u"November"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        UpgradeContext same = context();
        same.steamRunning = {u"14"_s};
        QCOMPARE(m_upgrader->upgrade(scan(u"November"_s, u"14"_s, InstallState::Installed, Launcher::Heroic), same).outcome,
                 GameUpgradeResult::Upgraded);
    }

    // U10: a failed write is an Important error with the game as source;
    // other games go on.
    void failureReported()
    {
        test::writeDll(folder(u"Broken"_s) + u"/bin/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        test::writeDll(folder(u"Oscar"_s) + u"/nvngx_dlss.dll"_s, ver(310, 2, 0, 0));
        const QList<ScannedGame> games{scan(u"Broken"_s, u"15"_s), scan(u"Oscar"_s, u"16"_s)};
        QVERIFY(QFile::setPermissions(folder(u"Broken"_s) + u"/bin"_s, QFile::ReadOwner | QFile::ExeOwner));
        const QList<GameUpgradeResult> results = m_upgrader->upgradeAll(games, context());
        QCOMPARE(results[0].outcome, GameUpgradeResult::Failed);
        QVERIFY(!results[0].error.isEmpty());
        QCOMPARE(results[1].outcome, GameUpgradeResult::Upgraded);
        QVERIFY(std::ranges::any_of(g_log, [](const Logged &l) {
            return l.important && l.game == u"Broken"_s && l.type != QtInfoMsg;
        }));
        QCOMPARE(upgradeSummaryText(results), u"Upgraded 1 game (1 file); 1 couldn't be upgraded (see the log)"_s);
    }

    void summaryText()
    {
        const auto result = [](GameUpgradeResult::Outcome outcome, int files) {
            GameUpgradeResult r;
            r.outcome = outcome;
            for (int i = 0; i < files; ++i)
                r.changes.append(u"x"_s);
            return r;
        };
        QCOMPARE(upgradeSummaryText({}), u"All games are up to date"_s);
        QCOMPARE(upgradeSummaryText({result(GameUpgradeResult::UpToDate, 0),
                                     result(GameUpgradeResult::SkippedAntiCheat, 0)}),
                 u"All games are up to date"_s);
        QCOMPARE(upgradeSummaryText({result(GameUpgradeResult::Upgraded, 1)}), u"Upgraded 1 game (1 file)"_s);
        QCOMPARE(upgradeSummaryText({result(GameUpgradeResult::Upgraded, 3), result(GameUpgradeResult::Upgraded, 2),
                                     result(GameUpgradeResult::UpToDate, 0)}),
                 u"Upgraded 2 games (5 files)"_s);
        QCOMPARE(upgradeSummaryText({result(GameUpgradeResult::Upgraded, 1), result(GameUpgradeResult::Waiting, 0),
                                     result(GameUpgradeResult::Waiting, 0)}),
                 u"Upgraded 1 game (1 file); 2 wait until they close"_s);
    }
};

QTEST_GUILESS_MAIN(TestGameUpgrader)
#include "tst_gameupgrader.moc"
