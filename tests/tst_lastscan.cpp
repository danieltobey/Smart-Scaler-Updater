// The saved last scan (spec 04 W4, item 10, verification 4).

#include "Scan.h"
#include "TestSupport.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

class TestLastScan : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void roundTrip()
    {
        QTemporaryDir dir;
        test::writeDll(dir.filePath(u"Game/a/nvngx_dlss.dll"_s), ver(310, 9, 1, 0));
        test::writeFile(dir.filePath(u"Game/b/nvngx_dlssg.dll"_s), "not a PE file");
        Game g;
        g.name = u"Game"_s;
        g.launcher = Launcher::Heroic;
        g.store = u"GOG"_s;
        g.storeId = u"123"_s;
        g.folder = QFileInfo(dir.filePath(u"Game"_s)).canonicalFilePath();
        g.platform = Platform::PossiblyWindows;
        g.compatTool = u"GE-Proton10-34"_s;
        g.installState = InstallState::Busy;
        g.alsoIn = {Launcher::Lutris};
        g.sharedStoreIds = {u"456"_s};
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Unknown version"_s));
        ScannedGame s{g, LibraryScanner(Catalogue::builtIn(), nullptr).scan(g.folder)};
        s.libraries.files[0].wentDownFrom = ver(310, 9, 2, 0);
        s.libraries.files[0].developmentBuild = true;
        s.libraries.changedByGameUpdate = true;
        s.libraries.antiCheatFiles = {u"Easy Anti-Cheat"_s};

        LastScan saved;
        saved.time = QDateTime::currentDateTime();
        saved.games = {s};
        const QString path = dir.filePath(u"data/last-scan.json"_s);
        QVERIFY(saved.save(path));

        const std::optional<LastScan> loaded = LastScan::load(path, Catalogue::builtIn());
        QVERIFY(loaded);
        QCOMPARE(loaded->time, saved.time);
        QCOMPARE(loaded->games.size(), 1);
        const Game &lg = loaded->games[0].game;
        QCOMPARE(lg.name, g.name);
        QCOMPARE(lg.launcher, g.launcher);
        QCOMPARE(lg.store, g.store);
        QCOMPARE(lg.storeId, g.storeId);
        QCOMPARE(lg.folder, g.folder);
        QCOMPARE(lg.platform, g.platform);
        QCOMPARE(lg.compatTool, g.compatTool);
        QCOMPARE(lg.alsoIn, g.alsoIn);
        QCOMPARE(lg.sharedStoreIds, g.sharedStoreIds);
        QCOMPARE(lg.installState, InstallState::Installed); // never saved (spec 02 item 8)

        const GameLibraries &libs = loaded->games[0].libraries;
        QVERIFY(libs.changedByGameUpdate);
        QCOMPARE(libs.root, g.folder);
        QCOMPARE(libs.files.size(), 2);
        QCOMPARE(libs.files[0].relativePath, u"a/nvngx_dlss.dll"_s);
        QCOMPARE(libs.files[0].entry, Catalogue::builtIn().match(u"nvngx_dlss.dll"));
        QCOMPARE(libs.files[0].version, ver(310, 9, 1, 0));
        QCOMPARE(libs.files[0].original, ver(310, 9, 1, 0));
        QCOMPARE(libs.files[0].originalSource, u"first seen"_s);
        QCOMPARE(libs.files[0].wentDownFrom, ver(310, 9, 2, 0));
        QVERIFY(libs.files[0].developmentBuild); // spec 07 U7
        QVERIFY(!libs.files[1].developmentBuild);
        QCOMPARE(libs.antiCheatFiles, QStringList{u"Easy Anti-Cheat"_s}); // spec 07 U4.1
        QVERIFY(!libs.files[1].version);
        QVERIFY(!libs.files[1].versionError.isEmpty());
        QCOMPARE(libs.columnText(u"a"_s, u"DLSS"_s), u"310.9.1"_s);
    }

    void missingOrUnreadable()
    {
        QTemporaryDir dir;
        QVERIFY(!LastScan::load(dir.filePath(u"none.json"_s), Catalogue::builtIn()));
        test::writeFile(dir.filePath(u"bad.json"_s), "{\"format\": 99}");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Ignoring unreadable"_s));
        QVERIFY(!LastScan::load(dir.filePath(u"bad.json"_s), Catalogue::builtIn()));
    }
};

QTEST_GUILESS_MAIN(TestLastScan)
#include "tst_lastscan.moc"
