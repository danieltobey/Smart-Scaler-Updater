// Watching launcher records and searched folders (spec 02 items 11, 14;
// verification 4, 6).

#include "Discovery.h"
#include "DiscoveryWatcher.h"
#include "TestSupport.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;

class TestWatcher : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void launcherRecords()
    {
        QTemporaryDir dir;
        const QString home = QFileInfo(dir.path()).canonicalFilePath();
        test::buildFixtureHome(home);
        Discovery d({home, false, {}}, Catalogue::builtIn());
        d.scan();

        DiscoveryWatcher w;
        w.setDelay(100);
        w.watchLaunchers(d.launcherWatchPaths());
        QSignalSpy launchers(&w, &DiscoveryWatcher::launcherChanged);
        QSignalSpy folders(&w, &DiscoveryWatcher::searchedFolderChanged);

        // A new manifest, then its removal: Steam only, combined into one signal.
        const QString manifest = home + u"/.local/share/Steam/steamapps/appmanifest_99.acf"_s;
        test::writeFile(manifest, "\"AppState\" { \"appid\" \"99\" }");
        QVERIFY(QFile::remove(manifest));
        QTRY_COMPARE(launchers.size(), 1);
        QTest::qWait(300);
        QCOMPARE(launchers.size(), 1);
        QCOMPARE(launchers[0][0].value<Launcher>(), Launcher::Steam);
        QCOMPARE(folders.size(), 0);

        // Heroic's records changing gives Heroic only.
        launchers.clear();
        test::writeFile(home + u"/.var/app/com.heroicgameslauncher.hgl/config/heroic/sideload_apps/library.json"_s,
                        "{\"games\": []}");
        QTRY_COMPARE(launchers.size(), 1);
        QCOMPARE(launchers[0][0].value<Launcher>(), Launcher::Heroic);
    }

    void searchedFolders()
    {
        QTemporaryDir dir;
        const QString home = QFileInfo(dir.path()).canonicalFilePath();
        test::buildFixtureHome(home);
        Discovery d({home, true, {}}, Catalogue::builtIn());
        d.scan();
        QStringList places;
        for (const SearchPlace &p : d.searchPlaces())
            places << p.path;

        // Off: searched folders aren't watched.
        DiscoveryWatcher off;
        off.watchLaunchers(d.launcherWatchPaths());
        QVERIFY(!off.watchedPaths().contains(home + u"/Games/Papa/sub"_s));

        DiscoveryWatcher w;
        w.setDelay(100);
        w.watchSearchPlaces(places);
        QVERIFY(w.watchedPaths().contains(home + u"/Games/Papa/sub"_s));
        QSignalSpy folders(&w, &DiscoveryWatcher::searchedFolderChanged);

        // A library appears deep inside a searched game folder.
        test::writeDll(home + u"/Games/Hotel/bin/nvngx_dlss.dll"_s, test::ver(310, 9, 1, 0));
        QTRY_VERIFY(!folders.isEmpty());
        QTest::qWait(300);
        const QString changed = folders.last()[0].toString();
        QVERIFY2(changed.startsWith(home + u"/Games/Hotel"_s), qPrintable(changed));

        // Re-searching it touches that folder only: Hotel is a Heroic game, so it
        // stays merged; a new folder with a library becomes a game.
        test::writeDll(home + u"/Games/Uniform/x/libxess.dll"_s, test::ver(2, 0, 0, 0));
        QTRY_VERIFY(std::ranges::any_of(folders, [&](const QList<QVariant> &args) {
            return args[0].toString().startsWith(home + u"/Games"_s);
        }));
        const QList<Game> games = d.researchFolder(home + u"/Games/Uniform/x"_s);
        QVERIFY(std::ranges::any_of(games, [](const Game &g) { return g.name == u"Uniform"; }));
        QCOMPARE(std::ranges::count_if(games, [](const Game &g) { return g.name == u"Hotel Sideloaded"; }), 1);
    }
};

QTEST_GUILESS_MAIN(TestWatcher)
#include "tst_watcher.moc"
