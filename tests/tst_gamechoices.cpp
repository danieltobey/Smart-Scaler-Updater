// Version choices, notes and ratings per game (spec 06 V3-V5, V9, V12), the
// selectors paired files share (V1), and game keys.

#include "Catalogue.h"
#include "Game.h"
#include "GameChoices.h"
#include "TestSupport.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

class TestGameChoices : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void defaultsToLatest()
    {
        QTemporaryDir dir;
        GameChoices choices(dir.filePath(u"choices.json"_s));
        QVERIFY(choices.load());
        QCOMPARE(choices.choice(u"steam:1"_s, u"DLSS"_s), VersionChoice::latest());
        QVERIFY(!choices.choice(u"steam:1"_s, u"DLSS"_s).isLocked());
        QVERIFY(!choices.isWaiting(u"steam:1"_s, u"DLSS"_s));
        QVERIFY(choices.gameKeys().isEmpty());
        // Nothing stored, nothing written.
        QVERIFY(!QFile::exists(choices.path()));
    }

    void lockAndBackToLatest()
    {
        QTemporaryDir dir;
        GameChoices choices(dir.filePath(u"choices.json"_s));
        choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 7, 0, 0)));
        QVERIFY(choices.choice(u"steam:1"_s, u"DLSS"_s).isLocked());
        QCOMPARE(choices.choice(u"steam:1"_s, u"DLSS"_s), VersionChoice::specific(ver(310, 7, 0, 0)));
        // Other selectors and games are untouched.
        QCOMPARE(choices.choice(u"steam:1"_s, u"DLSS FG"_s), VersionChoice::latest());
        QCOMPARE(choices.choice(u"steam:2"_s, u"DLSS"_s), VersionChoice::latest());

        choices.setChoice(u"steam:1"_s, u"FSR"_s, VersionChoice::original());
        QCOMPARE(choices.choice(u"steam:1"_s, u"FSR"_s).kind, VersionChoice::Original);
        QVERIFY(choices.choice(u"steam:1"_s, u"FSR"_s).isLocked());

        choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::latest());
        choices.setChoice(u"steam:1"_s, u"FSR"_s, VersionChoice::latest());
        QCOMPARE(choices.choice(u"steam:1"_s, u"DLSS"_s), VersionChoice::latest());
        QVERIFY(choices.gameKeys().isEmpty()); // back at defaults: nothing kept
    }

    void waitingFlag()
    {
        QTemporaryDir dir;
        GameChoices choices(dir.filePath(u"choices.json"_s));
        choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 7, 0, 0)));
        choices.setWaiting(u"steam:1"_s, u"DLSS"_s, true);
        choices.setWaiting(u"steam:2"_s, u"XeSS"_s, true);
        QVERIFY(choices.isWaiting(u"steam:1"_s, u"DLSS"_s));
        auto waiting = choices.waiting();
        std::ranges::sort(waiting);
        QCOMPARE(waiting, (QList<std::pair<QString, QString>>{{u"steam:1"_s, u"DLSS"_s}, {u"steam:2"_s, u"XeSS"_s}}));
        choices.setWaiting(u"steam:1"_s, u"DLSS"_s, false);
        QVERIFY(!choices.isWaiting(u"steam:1"_s, u"DLSS"_s));
        QCOMPARE(choices.waiting().size(), 1);
    }

    void notesAndRatings()
    {
        QTemporaryDir dir;
        GameChoices choices(dir.filePath(u"choices.json"_s));
        const QString game = u"steam:1"_s;
        choices.setNote(game, u"DLSS"_s, ver(310, 9, 1, 0), u"Ghosting on foliage"_s);
        choices.setRating(game, u"DLSS"_s, ver(310, 9, 1, 0), Rating::Down);
        choices.setRating(game, u"DLSS"_s, ver(310, 7, 0, 0), Rating::Up);

        QCOMPARE(choices.note(game, u"DLSS"_s, ver(310, 9, 1, 0)), u"Ghosting on foliage"_s);
        QCOMPARE(choices.rating(game, u"DLSS"_s, ver(310, 9, 1, 0)), Rating::Down);
        QCOMPARE(choices.rating(game, u"DLSS"_s, ver(310, 7, 0, 0)), Rating::Up);
        QCOMPARE(choices.note(game, u"DLSS"_s, ver(310, 7, 0, 0)), QString());
        // Per version, per selector and per game.
        QCOMPARE(choices.rating(game, u"DLSS FG"_s, ver(310, 9, 1, 0)), Rating::None);
        QCOMPARE(choices.note(u"steam:2"_s, u"DLSS"_s, ver(310, 9, 1, 0)), QString());
        QCOMPARE(choices.annotatedVersions(game, u"DLSS"_s), (QSet<Version>{ver(310, 9, 1, 0), ver(310, 7, 0, 0)}));
        // Ratings are reference only: the choice stays Latest (Q10).
        QCOMPARE(choices.choice(game, u"DLSS"_s), VersionChoice::latest());

        // Clearing both drops the version.
        choices.setRating(game, u"DLSS"_s, ver(310, 7, 0, 0), Rating::None);
        QCOMPARE(choices.annotatedVersions(game, u"DLSS"_s), QSet<Version>{ver(310, 9, 1, 0)});
        choices.setNote(game, u"DLSS"_s, ver(310, 9, 1, 0), QString());
        QCOMPARE(choices.annotatedVersions(game, u"DLSS"_s), QSet<Version>{ver(310, 9, 1, 0)}); // rating still there
        choices.setRating(game, u"DLSS"_s, ver(310, 9, 1, 0), Rating::None);
        QVERIFY(choices.gameKeys().isEmpty());
    }

    void persistence()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"sub/choices.json"_s);
        {
            GameChoices choices(path);
            choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 7, 0, 0)));
            choices.setChoice(u"steam:1"_s, u"FSR"_s, VersionChoice::original());
            choices.setWaiting(u"steam:1"_s, u"FSR"_s, true);
            choices.setNote(u"heroic:epic:abc"_s, u"XeSS"_s, ver(2, 0, 2, 68), u"Fine"_s);
            choices.setRating(u"heroic:epic:abc"_s, u"XeSS"_s, ver(2, 0, 2, 68), Rating::Up);
        }
        QVERIFY(QFile::exists(path));
        GameChoices loaded(path);
        QVERIFY(loaded.load());
        QCOMPARE(loaded.choice(u"steam:1"_s, u"DLSS"_s), VersionChoice::specific(ver(310, 7, 0, 0)));
        QCOMPARE(loaded.choice(u"steam:1"_s, u"FSR"_s), VersionChoice::original());
        QVERIFY(loaded.isWaiting(u"steam:1"_s, u"FSR"_s));
        QVERIFY(!loaded.isWaiting(u"steam:1"_s, u"DLSS"_s));
        QCOMPARE(loaded.note(u"heroic:epic:abc"_s, u"XeSS"_s, ver(2, 0, 2, 68)), u"Fine"_s);
        QCOMPARE(loaded.rating(u"heroic:epic:abc"_s, u"XeSS"_s, ver(2, 0, 2, 68)), Rating::Up);
        auto keys = loaded.gameKeys();
        keys.sort();
        QCOMPARE(keys, (QStringList{u"heroic:epic:abc"_s, u"steam:1"_s}));
    }

    void unreadableFileIgnored()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"choices.json"_s);
        test::writeFile(path, "{\"format\": 99}");
        GameChoices choices(path);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Ignoring unreadable"_s));
        QVERIFY(!choices.load());
        QCOMPARE(choices.choice(u"steam:1"_s, u"DLSS"_s), VersionChoice::latest());
    }

    void removeGame()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"choices.json"_s);
        GameChoices choices(path);
        choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 7, 0, 0)));
        choices.setNote(u"steam:1"_s, u"DLSS"_s, ver(310, 7, 0, 0), u"Best"_s);
        choices.setChoice(u"steam:2"_s, u"DLSS"_s, VersionChoice::original());
        choices.removeGame(u"steam:1"_s);
        QCOMPARE(choices.gameKeys(), QStringList{u"steam:2"_s});
        QCOMPARE(choices.note(u"steam:1"_s, u"DLSS"_s, ver(310, 7, 0, 0)), QString());
        GameChoices loaded(path);
        QVERIFY(loaded.load());
        QCOMPARE(loaded.gameKeys(), QStringList{u"steam:2"_s});
    }

    void lockedVersions()
    {
        QTemporaryDir dir;
        GameChoices choices(dir.filePath(u"choices.json"_s));
        choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 7, 0, 0)));
        choices.setChoice(u"steam:2"_s, u"DLSS"_s, VersionChoice::specific(ver(310, 5, 0, 0)));
        choices.setChoice(u"steam:3"_s, u"DLSS"_s, VersionChoice::original());
        choices.setChoice(u"steam:4"_s, u"DLSS FG"_s, VersionChoice::specific(ver(310, 2, 1, 0)));
        choices.setRating(u"steam:5"_s, u"DLSS"_s, ver(3, 7, 20, 0), Rating::Up); // a rating isn't a lock
        QCOMPARE(choices.lockedVersions(u"DLSS"_s), (QSet<Version>{ver(310, 7, 0, 0), ver(310, 5, 0, 0)}));
        QCOMPARE(choices.lockedVersions(u"DLSS FG"_s), QSet<Version>{ver(310, 2, 1, 0)});
        QVERIFY(choices.lockedVersions(u"XeSS"_s).isEmpty());
    }

    void selectorsPairFiles()
    {
        const Catalogue &c = Catalogue::builtIn();
        QCOMPARE(Catalogue::selectors(),
                 (QStringList{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s, u"FSR"_s, u"XeSS"_s, u"XeSS FG"_s}));
        auto selector = [&](const char *name) { return c.match(QString::fromLatin1(name))->selector; };
        auto lead = [&](const char *name) { return c.match(QString::fromLatin1(name))->isLead(); };

        QCOMPARE(selector("nvngx_dlss.dll"), u"DLSS"_s);
        QCOMPARE(selector("nvngx_dlssg.dll"), u"DLSS FG"_s);
        QCOMPARE(selector("nvngx_dlssd.dll"), u"DLSS RR"_s);
        // FSR's set moves together under one selector, led by the upscaler.
        QCOMPARE(selector("amd_fidelityfx_upscaler_dx12.dll"), u"FSR"_s);
        QCOMPARE(selector("amd_fidelityfx_framegeneration_dx12.dll"), u"FSR"_s);
        QCOMPARE(selector("amd_fidelityfx_loader_dx12.dll"), u"FSR"_s);
        QCOMPARE(selector("amd_fidelityfx_dx12.dll"), u"FSR"_s);
        QVERIFY(lead("amd_fidelityfx_upscaler_dx12.dll"));
        QVERIFY(lead("amd_fidelityfx_dx12.dll"));
        QVERIFY(!lead("amd_fidelityfx_framegeneration_dx12.dll"));
        QVERIFY(!lead("amd_fidelityfx_loader_dx12.dll"));
        // XeSS FG pairs libxess_fg with XeLL.
        QCOMPARE(selector("libxess.dll"), u"XeSS"_s);
        QCOMPARE(selector("libxess_fg.dll"), u"XeSS FG"_s);
        QCOMPARE(selector("libxell.dll"), u"XeSS FG"_s);
        QVERIFY(lead("libxess_fg.dll"));
        QVERIFY(!lead("libxell.dll"));
        // Files without a selector: shown only and Streamline.
        QVERIFY(selector("nvngx_deepdvc.dll").isEmpty());
        QVERIFY(selector("sl.interposer.dll").isEmpty());
        QVERIFY(selector("ffx_fsr3_x64.dll").isEmpty());
        // Phase 2: FSR FG is no longer a table column; the columns are the selectors.
        QVERIFY(!Catalogue::columns().contains(u"FSR FG"_s));
        QCOMPARE(Catalogue::columns(), Catalogue::selectors());
    }

    void unknownSelectorRejected()
    {
        const QByteArray json = "{\"format\":1,\"libraries\":[{\"name\":\"a.dll\",\"brand\":\"DLSS\","
                                "\"role\":\"upgradable\",\"column\":\"DLSS\",\"selector\":\"Nope\"}]}";
        QString error;
        QVERIFY(!Catalogue::fromJson(json, &error));
        QVERIFY2(error.contains(u"selector"_s), qPrintable(error));
    }

    // Spec 07 U4, U10: per-game known anti-cheat and logged
    // skips, saved beside the selectors; defaults aren't stored.
    void upgradeFlags()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"choices.json"_s);
        {
            GameChoices choices(path);
            QVERIFY(choices.knownAntiCheats(u"steam:1"_s).isEmpty());
            QVERIFY(choices.loggedSkips(u"steam:1"_s).isEmpty());
            choices.setKnownAntiCheats(u"steam:2"_s, {u"GameGuard"_s, u"Easy Anti-Cheat"_s, u"GameGuard"_s});
            choices.setLoggedSkips(u"steam:3"_s, {u"no NVIDIA"_s});
            choices.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::original());
            // A game with only these still counts.
            const QStringList keys = choices.gameKeys();
            QCOMPARE(QSet<QString>(keys.begin(), keys.end()), (QSet<QString>{u"steam:1"_s, u"steam:2"_s, u"steam:3"_s}));
        }
        GameChoices loaded(path);
        QVERIFY(loaded.load());
        QCOMPARE(loaded.choice(u"steam:1"_s, u"DLSS"_s).kind, VersionChoice::Original);
        QCOMPARE(loaded.knownAntiCheats(u"steam:2"_s), (QStringList{u"Easy Anti-Cheat"_s, u"GameGuard"_s}));
        QCOMPARE(loaded.loggedSkips(u"steam:3"_s), QStringList{u"no NVIDIA"_s});
        QCOMPARE(loaded.gameKeys().size(), 3);

        // Back at the defaults: nothing kept.
        loaded.setChoice(u"steam:1"_s, u"DLSS"_s, VersionChoice::latest());
        loaded.setKnownAntiCheats(u"steam:2"_s, {});
        QCOMPARE(loaded.gameKeys(), QStringList{u"steam:3"_s});
        loaded.removeGame(u"steam:3"_s);
        QVERIFY(loaded.gameKeys().isEmpty());
        GameChoices reloaded(path);
        QVERIFY(reloaded.load());
        QVERIFY(reloaded.gameKeys().isEmpty());
        QVERIFY(reloaded.loggedSkips(u"steam:3"_s).isEmpty());
    }

    // Spec 06 V8a's mark, and moving a game's data to a new key (spec 04 W10).
    void filesPutBackAndRename()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"choices.json"_s);
        const QString portal = u"folder:/run/flatpak/doc/abc/Games/Gta"_s;
        const QString real = u"folder:/home/u/Games/Gta"_s;
        {
            GameChoices choices(path);
            QVERIFY(!choices.filesPutBack(portal));
            choices.setFilesPutBack(portal, true);
            choices.setChoice(portal, u"DLSS"_s, VersionChoice::original());
        }
        GameChoices loaded(path);
        QVERIFY(loaded.load());
        QVERIFY(loaded.filesPutBack(portal));
        loaded.renameGame(portal, real);
        QVERIFY(!loaded.filesPutBack(portal));
        QVERIFY(loaded.filesPutBack(real));
        QCOMPARE(loaded.choice(real, u"DLSS"_s).kind, VersionChoice::Original);
        QCOMPARE(loaded.gameKeys(), QStringList{real});
        // A key that already has data isn't overwritten.
        loaded.setChoice(portal, u"FSR"_s, VersionChoice::original());
        loaded.renameGame(portal, real);
        QCOMPARE(loaded.choice(real, u"FSR"_s).kind, VersionChoice::Latest);
        QCOMPARE(loaded.choice(portal, u"FSR"_s).kind, VersionChoice::Original);
        GameChoices reloaded(path);
        QVERIFY(reloaded.load());
        QVERIFY(reloaded.filesPutBack(real));
        reloaded.setFilesPutBack(real, false);
        reloaded.setChoice(real, u"DLSS"_s, VersionChoice::latest());
        reloaded.removeGame(portal);
        QVERIFY(reloaded.gameKeys().isEmpty());
    }

    void gameKeys()
    {
        Game steam;
        steam.launcher = Launcher::Steam;
        steam.storeId = u"1234"_s;
        steam.folder = u"/games/a"_s;
        QCOMPARE(gameKey(steam), u"steam:1234"_s);

        Game heroic;
        heroic.launcher = Launcher::Heroic;
        heroic.store = u"Epic"_s;
        heroic.storeId = u"fn"_s;
        QCOMPARE(gameKey(heroic), u"heroic:epic:fn"_s);

        Game shortcut;
        shortcut.launcher = Launcher::SteamShortcut;
        shortcut.storeId = u"999"_s;
        QCOMPARE(gameKey(shortcut), u"steamshortcut:999"_s);

        Game folder;
        folder.launcher = Launcher::FolderSearch;
        folder.folder = u"/games/b"_s;
        QCOMPARE(gameKey(folder), u"folder:/games/b"_s);
    }
};

QTEST_GUILESS_MAIN(TestGameChoices)
#include "tst_gamechoices.moc"
