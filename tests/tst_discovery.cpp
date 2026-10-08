// Game discovery (spec 02) against the fixture home folder.

#include "Discovery.h"
#include "OtherReaders.h"
#include "SteamReader.h"
#include "TestSupport.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;

namespace {

const Game *byName(const QList<Game> &games, QStringView name)
{
    for (const Game &g : games) {
        if (g.name == name)
            return &g;
    }
    return nullptr;
}

QStringList names(const QList<Game> &games)
{
    QStringList out;
    for (const Game &g : games)
        out << g.name;
    return out;
}

} // namespace

class TestDiscovery : public QObject {
    Q_OBJECT
private:
    QTemporaryDir m_dir;
    QString m_home;

    QString path(const QString &relative) const { return QFileInfo(m_home + u'/' + relative).canonicalFilePath(); }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        m_home = QFileInfo(m_dir.path()).canonicalFilePath();
        test::buildFixtureHome(m_home);
    }

    // Items 3, 6, 8, 9 (verification 1, 3).
    void steam()
    {
        SteamReader reader(m_home);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"library folder missing.*UnpluggedDrive"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"can't read .*appmanifest_40"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Echo Uninstalled folder missing"_s));
        const QList<Game> games = reader.read();
        // The ~/.steam/steam link and the real folder are read once.
        QCOMPARE(names(games), (QStringList{u"Alpha Strike"_s, u"Bravo Racing"_s, u"Charlie Native"_s,
                                            u"Golf Lutris"_s, u"Golf Lutris - Multiplayer"_s, u"Foxtrot Never Started"_s,
                                            u"Zulu Mystery"_s, u"Foxtrot Far Away"_s}));

        const Game *alpha = byName(games, u"Alpha Strike");
        QCOMPARE(alpha->storeId, u"10"_s);
        QCOMPARE(alpha->folder, path(u".local/share/Steam/steamapps/common/Alpha Strike"_s));
        QCOMPARE(alpha->platform, Platform::Windows);
        QCOMPARE(alpha->compatTool, u"GE-Proton10-34"_s);
        QCOMPARE(alpha->installState, InstallState::Installed);

        const Game *bravo = byName(games, u"Bravo Racing");
        QCOMPARE(bravo->installState, InstallState::UpdatePending); // StateFlags 6
        QCOMPARE(bravo->platform, Platform::Windows);               // has a Proton prefix
        QCOMPARE(bravo->compatTool, u"proton_experimental"_s);

        // Definitely or possibly Windows, Linux, or inconclusive (from Daniel).
        QCOMPARE(byName(games, u"Charlie Native")->platform, Platform::Linux); // a "#!" program
        QCOMPARE(byName(games, u"Charlie Native")->compatTool, QString());
        QCOMPARE(byName(games, u"Foxtrot Never Started")->platform, Platform::PossiblyWindows); // .exe, no prefix
        QCOMPARE(byName(games, u"Foxtrot Never Started")->compatTool, u"proton_experimental"_s);
        QCOMPARE(byName(games, u"Zulu Mystery")->platform, Platform::Unknown);
        QCOMPARE(byName(games, u"Foxtrot Far Away")->folder,
                 path(u"SecondDrive/SteamLibrary/steamapps/common/Foxtrot Far Away"_s));
        QVERIFY(!byName(games, u"Proton Experimental")); // Steam's tools aren't games
        QCOMPARE(reader.commonFolders().size(), 2);
    }

    // Item 9, R9: StateFlags read as flags; queued updates apart from active work.
    void steamInstallStates_data()
    {
        QTest::addColumn<QString>("flags");
        QTest::addColumn<InstallState>("expected");
        QTest::newRow("fully installed") << u"4"_s << InstallState::Installed;
        QTest::newRow("update queued") << u"6"_s << InstallState::UpdatePending;
        QTest::newRow("running") << u"68"_s << InstallState::Installed;
        QTest::newRow("queued, running") << u"70"_s << InstallState::UpdatePending;
        QTest::newRow("updating") << u"1030"_s << InstallState::Busy;       // 4 | 2 | UpdateStarted
        QTest::newRow("downloading") << u"1048582"_s << InstallState::Busy; // 4 | 2 | Downloading
        QTest::newRow("paused") << u"518"_s << InstallState::Busy;          // 4 | 2 | UpdatePaused
        QTest::newRow("validating") << u"131076"_s << InstallState::Busy;
        QTest::newRow("files missing") << u"36"_s << InstallState::Busy;
        QTest::newRow("not installed yet") << u"2"_s << InstallState::Busy;
        QTest::newRow("uninstalled") << u"1"_s << InstallState::Busy;
        QTest::newRow("empty") << QString() << InstallState::Busy;
        QTest::newRow("garbage") << u"four"_s << InstallState::Busy;
    }
    void steamInstallStates()
    {
        QFETCH(QString, flags);
        QFETCH(InstallState, expected);
        QCOMPARE(steamInstallState(flags), expected);
    }

    // Spec 07 U6: the install state Steam records now, from the manifest
    // beside a game's folder; nothing when there is none to read.
    void steamInstallStateNow()
    {
        const QString steamapps = path(u".local/share/Steam/steamapps"_s);
        const QString alpha = steamapps + u"/common/Alpha Strike"_s;
        QCOMPARE(readSteamInstallState(alpha, u"10"_s), InstallState::Installed);   // StateFlags 4
        QCOMPARE(readSteamInstallState(steamapps + u"/common/Bravo Racing"_s, u"20"_s),
                 InstallState::UpdatePending);                                          // StateFlags 6
        QVERIFY(!readSteamInstallState(alpha, u"999"_s));                               // no manifest
        QVERIFY(!readSteamInstallState(path(u"Games/Hotel"_s), u"10"_s));                // not a Steam library
        QVERIFY(!readSteamInstallState(QString(), u"10"_s));

        // Steam starts updating it: the manifest says so at once.
        const QString manifest = steamapps + u"/appmanifest_10.acf"_s;
        QFile f(manifest);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray original = f.readAll();
        f.close();
        QByteArray updating = original;
        updating.replace("\"StateFlags\"\t\t\"4\"", "\"StateFlags\"\t\t\"1026\"");
        QVERIFY(updating != original);
        test::writeFile(manifest, updating);
        QCOMPARE(readSteamInstallState(alpha, u"10"_s), InstallState::Busy);
        test::writeFile(manifest, original);
    }

    void steamShortcuts()
    {
        SteamShortcutReader reader(m_home);
        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"Home Launcher.*is not a game folder"_s));
        const QList<Game> games = reader.read();
        QCOMPARE(names(games), (QStringList{u"Oscar Shortcut"_s, u"Kilo via Steam"_s}));
        const Game *oscar = byName(games, u"Oscar Shortcut");
        QCOMPARE(oscar->storeId, u"3000000000"_s);
        QCOMPARE(oscar->folder, path(u"Games/Oscar"_s));
        QCOMPARE(oscar->compatTool, u"Proton-CachyOS Latest"_s);
        QCOMPARE(oscar->platform, Platform::Windows);
        QCOMPARE(byName(games, u"Kilo via Steam")->platform, Platform::PossiblyWindows);
        QCOMPARE(byName(games, u"Kilo via Steam")->compatTool, u"proton_experimental"_s);
    }

    void heroic()
    {
        HeroicReader reader(m_home);
        const QList<Game> games = reader.read();
        QStringList found = names(games);
        found.sort();
        QCOMPARE(found, (QStringList{u"Alpha Strike (Epic)"_s, u"Hotel Sideloaded"_s, u"India Epic"_s,
                                     u"Juliet GOG"_s}));
        const Game *hotel = byName(games, u"Hotel Sideloaded");
        QCOMPARE(hotel->store, u"Sideloaded"_s);
        QCOMPARE(hotel->compatTool, u"Proton-CachyOS Latest"_s);
        QCOMPARE(byName(games, u"India Epic")->compatTool, u"Wine Default"_s);
        QCOMPARE(byName(games, u"Juliet GOG")->platform, Platform::Linux);
        QCOMPARE(reader.installFolders(), QStringList{m_home + u"/Games/Heroic"_s});
    }

    void lutris()
    {
        const QString db = m_home + u"/.local/share/lutris/pga.db"_s;
        const QDateTime before = QFileInfo(db).lastModified();
        LutrisReader reader(m_home);
        const QList<Game> games = reader.read();
        QCOMPARE(names(games), (QStringList{u"Kilo Wine"_s, u"Golf Lutris"_s, u"Golf Multiplayer"_s, u"Not In Steam"_s}));
        const Game *kilo = byName(games, u"Kilo Wine");
        QCOMPARE(kilo->folder, path(u"Games/Kilo"_s)); // from the .yml's exe
        QCOMPARE(kilo->compatTool, u"lutris-GE-Proton8-26-x86_64"_s);
        QCOMPARE(byName(games, u"Golf Lutris")->linkedSteamAppId, u"70"_s);
        QCOMPARE(QFileInfo(db).lastModified(), before); // opened read-only (item 5)
    }

    void bottlesAndFaugus()
    {
        const QList<Game> bottles = BottlesReader(m_home).read();
        QCOMPARE(names(bottles), QStringList{u"Lima Bottled"_s});
        QCOMPARE(bottles[0].compatTool, u"soda-9.0-1"_s);
        QCOMPARE(bottles[0].folder, path(u"Games/Lima"_s));

        const QList<Game> faugus = FaugusReader(m_home).read();
        QCOMPARE(names(faugus), (QStringList{u"Mike Faugus"_s, u"November Native"_s}));
        QCOMPARE(byName(faugus, u"November Native")->platform, Platform::Linux);
        QCOMPARE(byName(faugus, u"Mike Faugus")->compatTool, u"GE-Proton"_s);
    }

    // Items 2, 7 (verification 2): one game per folder, through links too.
    void mergedList()
    {
        Discovery d({m_home, false, {}}, Catalogue::builtIn());
        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"Not In Steam runs through Steam"_s));
        const QList<Game> games = d.scan();
        QCOMPARE(names(games), (QStringList{u"Alpha Strike"_s, u"Bravo Racing"_s, u"Charlie Native"_s,
                                            u"Foxtrot Far Away"_s, u"Foxtrot Never Started"_s, u"Golf Lutris"_s, u"Hotel Sideloaded"_s,
                                            u"India Epic"_s, u"Juliet GOG"_s, u"Kilo Wine"_s, u"Lima Bottled"_s,
                                            u"Mike Faugus"_s, u"November Native"_s, u"Oscar Shortcut"_s,
                                            u"Zulu Mystery"_s}));
        // Games in several launchers are "Shared", and list each launcher (from Daniel).
        QCOMPARE(byName(games, u"Alpha Strike")->launcherLabel(), u"Shared"_s);
        QCOMPARE(byName(games, u"Alpha Strike")->launchersText(), u"Steam, Heroic"_s);
        QCOMPARE(byName(games, u"Alpha Strike")->launcher, Launcher::Steam); // Steam installs it
        // An add-on app sharing the folder is one game, and Lutris's link to it still finds it.
        QCOMPARE(byName(games, u"Golf Lutris")->launchersText(), u"Steam, Lutris"_s);
        QCOMPARE(byName(games, u"Golf Lutris")->sharedStoreIds, QStringList{u"71"_s});
        QCOMPARE(byName(games, u"Kilo Wine")->launchersText(), u"Lutris, Steam shortcut"_s);
        QCOMPARE(byName(games, u"Bravo Racing")->launcherLabel(), u"Steam"_s);
        // Without compatibility mode nothing is searched: Papa and Quebec aren't found.
        QVERIFY(!byName(games, u"Papa"));
        QVERIFY(!byName(games, u"Quebec Leftover"));
    }

    // Items 12, 13 (verification 5).
    void compatibilityModeAndExtraFolders()
    {
        Discovery off({m_home, false, {m_home + u"/Extra"_s, m_home + u"/Extra2"_s}}, Catalogue::builtIn());
        QList<Game> games = off.scan();
        // Extra folders are searched even with compatibility mode off.
        QVERIFY(byName(games, u"Romeo")); // top-level .exe: the folder is one game
        QCOMPARE(byName(games, u"Romeo")->folder, path(u"Extra/Romeo"_s));
        QVERIFY(byName(games, u"Sierra")); // a folder of games
        QVERIFY(!byName(games, u"Tango")); // no library
        QVERIFY(!byName(games, u"Papa"));

        Discovery on({m_home, true, {}}, Catalogue::builtIn());
        games = on.scan();
        const Game *papa = byName(games, u"Papa");
        QVERIFY(papa);
        QCOMPARE(papa->launcher, Launcher::FolderSearch);
        QCOMPARE(papa->launcherLabel(), u"Folder search"_s);
        QCOMPARE(papa->platform, Platform::PossiblyWindows);
        QCOMPARE(papa->folder, path(u"Games/Papa"_s)); // the folder under the place, not the DLL's
        QVERIFY(byName(games, u"Quebec Leftover")); // in steamapps/common, no manifest
        // Alpha (Steam) and Bravo (Steam) hold libraries too, but are merged, not repeated.
        QCOMPARE(names(games).count(u"Alpha Strike"_s), 1);
        QCOMPARE(byName(games, u"Bravo Racing")->launcher, Launcher::Steam);
        int searched = 0;
        for (const Game &g : games)
            searched += g.launcher == Launcher::FolderSearch;
        QCOMPARE(searched, 2);
    }

    // Item 10, 11 (in part): re-reading one launcher adds and removes its games.
    void rescanOneLauncher()
    {
        QTemporaryDir dir;
        const QString home = QFileInfo(dir.path()).canonicalFilePath();
        test::buildFixtureHome(home);
        Discovery d({home, false, {}}, Catalogue::builtIn());
        d.scan();
        const QString faugus = home + u"/.config/faugus-launcher/games.json"_s;
        test::writeFile(home + u"/Games/Xray/x.exe"_s, "MZ");
        test::writeFile(faugus, "[{\"gameid\":\"x\",\"title\":\"Xray New\",\"path\":\"" + home.toUtf8() + "/Games/Xray/x.exe\",\"runner\":\"\"}]");
        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"New game: Xray New"_s));
        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"Game removed: Mike Faugus"_s));
        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"Game removed: November Native"_s));
        const QList<Game> games = d.rescanLauncher(Launcher::Faugus);
        QVERIFY(byName(games, u"Xray New"));
        QVERIFY(!byName(games, u"Mike Faugus"));
        QCOMPARE(byName(games, u"Xray New")->compatTool, u"Faugus default"_s);
    }

    // Item 1: nothing is read before scan().
    void nothingBeforeScan()
    {
        Discovery d({m_home, true, {}}, Catalogue::builtIn());
        QVERIFY(d.games().isEmpty());
        QVERIFY(d.searchPlaces().isEmpty());
    }

    void noLaunchersInstalled()
    {
        QTemporaryDir empty;
        Discovery d({empty.path(), true, {}}, Catalogue::builtIn());
        QVERIFY(d.scan().isEmpty()); // and no warnings
    }
};

QTEST_GUILESS_MAIN(TestDiscovery)
#include "tst_discovery.moc"
