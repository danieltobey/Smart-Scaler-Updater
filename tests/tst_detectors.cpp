// Spec 07's detectors: anti-cheat by folder and by AreWeAntiCheatYet's list
// (U4), graphics card vendors (U5), games Steam is running (U6) and launch
// options that upgrade (U3a). Verification steps 3, 5 and 6, detection half.

#include "AntiCheat.h"
#include "Game.h"
#include "Gpus.h"
#include "LaunchOptions.h"
#include "SteamRunning.h"
#include "TestSupport.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;

namespace {

QString detectors(const QString &path)
{
    return test::fixturesDir() + u"/detectors/"_s + path;
}

QString readText(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

Game steamGame(const QString &appId, const QString &name = {})
{
    Game g;
    g.launcher = Launcher::Steam;
    g.storeId = appId;
    g.name = name;
    return g;
}

Game heroicGame(const QString &name)
{
    Game g;
    g.launcher = Launcher::Heroic;
    g.store = u"Epic"_s;
    g.storeId = u"abc"_s;
    g.name = name;
    return g;
}

QSet<QString> ids(std::initializer_list<const char16_t *> list)
{
    QSet<QString> out;
    for (const char16_t *s : list)
        out.insert(QString::fromUtf16(s));
    return out;
}

} // namespace

class TestDetectors : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // --- U4.1: the folder check -------------------------------------------

    void antiCheatFolders_data()
    {
        QTest::addColumn<QString>("game");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("EasyAntiCheat/") << u"EasyAntiCheatGame"_s << QStringList{u"Easy Anti-Cheat"_s};
        QTest::newRow("EasyAntiCheat_EOS*") << u"EosGame"_s << QStringList{u"Easy Anti-Cheat"_s};
        QTest::newRow("BattlEye/, three levels down") << u"BattlEyeGame"_s << QStringList{u"BattlEye"_s};
        QTest::newRow("BEService*") << u"BEServiceGame"_s << QStringList{u"BattlEye"_s};
        QTest::newRow("GameGuard/ (HELLDIVERS 2)") << u"GameGuardGame"_s << QStringList{u"nProtect GameGuard"_s};
        QTest::newRow("start_protected_game.exe") << u"ProtectedGame"_s << QStringList{u"Easy Anti-Cheat"_s};
        QTest::newRow("*AntiCheat*.exe (ARC Raiders)") << u"GenericGame"_s << QStringList{u"anti-cheat"_s};
        QTest::newRow("names ignore case") << u"UpperCaseGame"_s << QStringList{u"Easy Anti-Cheat"_s};
        // Sorted, and the generic name dropped when a specific one is found.
        QTest::newRow("several") << u"TwoGame"_s << QStringList{u"BattlEye"_s, u"Easy Anti-Cheat"_s};
        QTest::newRow("deeper than a few levels") << u"TooDeepGame"_s << QStringList{};
        // A readme or a file named like the folder isn't a marker.
        QTest::newRow("none") << u"CleanGame"_s << QStringList{};
        QTest::newRow("missing folder") << u"NoSuchGame"_s << QStringList{};
    }

    void antiCheatFolders()
    {
        QFETCH(QString, game);
        QFETCH(QStringList, expected);
        QCOMPARE(findAntiCheatFiles(detectors(u"games/"_s + game)), expected);
    }

    void antiCheatFolderNotFollowedThroughLinks()
    {
        QTemporaryDir dir;
        const QString game = dir.filePath(u"Game"_s);
        QVERIFY(QDir().mkpath(game));
        QVERIFY(QFile::link(detectors(u"games/EasyAntiCheatGame"_s), game + u"/linked"_s));
        QVERIFY(QFile::link(game, game + u"/loop"_s));
        QCOMPARE(findAntiCheatFiles(game), QStringList{});
        QCOMPARE(findAntiCheatFiles(QString()), QStringList{});
    }

    // --- U4.2: AreWeAntiCheatYet's list -----------------------------------

    void listBuiltIn()
    {
        const AntiCheatList list = AntiCheatList::builtIn();
        // 1167 games, less those whose only anti-cheats are ignored (965 on 2026-10-07's copy).
        QVERIFY2(list.size() > 900 && list.size() < 1167, qPrintable(QString::number(list.size())));
        // VAC, FairFight and PunkBuster don't count (Daniel, 2026-10-10): Counter-Strike
        // (VAC only) isn't listed; a game with VAC and another keeps the other.
        QCOMPARE(list.antiCheats(steamGame(u"10"_s)), QStringList{});
        QVERIFY(isIgnoredAntiCheat(u"vac"_s) && isIgnoredAntiCheat(u"Valve Anti-Cheat"_s)
                && isIgnoredAntiCheat(u"FairFight"_s) && isIgnoredAntiCheat(u"Punkbuster"_s));
        QVERIFY(!isIgnoredAntiCheat(u"Easy Anti-Cheat"_s));
        const auto mixed = AntiCheatList::fromJson(
            "[{\"name\": \"Mixed\", \"storeIds\": {\"steam\": \"77\"}, \"anticheats\": [\"VAC\", \"BattlEye\"]},"
            " {\"name\": \"Old\", \"storeIds\": {\"steam\": \"78\"}, \"anticheats\": [\"PunkBuster\", \"FairFight\"]}]");
        QVERIFY(mixed);
        QCOMPARE(mixed->antiCheats(steamGame(u"77"_s)), QStringList{u"BattlEye"_s});
        QCOMPARE(mixed->antiCheats(steamGame(u"78"_s)), QStringList{});
        // HELLDIVERS 2 and ARC Raiders by Steam app ID.
        QVERIFY(list.antiCheats(steamGame(u"553850"_s)).contains(u"nProtect GameGuard"_s));
        QVERIFY(list.antiCheats(steamGame(u"1808500"_s)).contains(u"Easy Anti-Cheat"_s));
        // Steam games only by app ID: the name alone doesn't count.
        QCOMPARE(list.antiCheats(steamGame(u"1"_s, u"Fortnite"_s)), QStringList{});
        // Other stores by exact name, ignoring case.
        QCOMPARE(list.antiCheats(heroicGame(u"fortnite"_s)), QStringList{u"Easy Anti-Cheat"_s});
        QCOMPARE(list.antiCheats(heroicGame(u"Fortnite Festival"_s)), QStringList{});
    }

    void listAreWeAntiCheatYetFormat()
    {
        const auto list = AntiCheatList::fromJson(readText(detectors(u"awacy-sample.json"_s)).toUtf8());
        QVERIFY(list);
        QCOMPARE(list->size(), 4); // "Quiet Game" has no anti-cheat
        QCOMPARE(list->antiCheats(steamGame(u"976730"_s)), QStringList{u"Easy Anti-Cheat"_s});
        QCOMPARE(list->antiCheats(steamGame(u"111"_s, u"Quiet Game"_s)), QStringList{});
        QCOMPARE(list->antiCheats(heroicGame(u"Quiet Game"_s)), QStringList{});
        QCOMPARE(list->antiCheats(heroicGame(u"FORTNITE"_s)), (QStringList{u"Easy Anti-Cheat"_s, u"BattlEye"_s}));
        // A game with a Steam ID in the list is still found by name in another store.
        QCOMPARE(list->antiCheats(heroicGame(u"ARC Raiders"_s)), QStringList{u"Easy Anti-Cheat"_s});
        // Listed without a Steam ID: a Steam game isn't matched by its name.
        QCOMPARE(list->antiCheats(steamGame(u"1"_s, u"Gears of War: Reloaded"_s)), QStringList{});
        Game shortcut = heroicGame(u"Gears of War: Reloaded"_s);
        shortcut.launcher = Launcher::SteamShortcut;
        QCOMPARE(list->antiCheats(shortcut), QStringList{u"Easy Anti-Cheat"_s});
    }

    void listTrimmedFormat()
    {
        const QByteArray json = "{\"source\":\"test\",\"games\":[\n"
                                "{\"name\":\"Alpha\",\"steam\":\"10\",\"anticheats\":[\"BattlEye\"]},\n"
                                "{\"name\":\"Beta\",\"anticheats\":[\"Vanguard\"]},\n"
                                "{\"name\":\"Gamma\",\"steam\":\"30\",\"anticheats\":[]}\n]}";
        const auto list = AntiCheatList::fromJson(json);
        QVERIFY(list);
        QCOMPARE(list->size(), 2);
        QCOMPARE(list->antiCheats(steamGame(u"10"_s)), QStringList{u"BattlEye"_s});
        QCOMPARE(list->antiCheats(heroicGame(u"beta"_s)), QStringList{u"Vanguard"_s});
        QCOMPARE(list->antiCheats(steamGame(u"30"_s)), QStringList{});
    }

    void listMalformed_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("html") << QByteArray("<html><body>404: Not Found</body></html>");
        QTest::newRow("truncated") << QByteArray("[{\"name\":\"Alpha\",\"anticheats\":[\"BattlEye\"]");
        QTest::newRow("empty list") << QByteArray("[]");
        QTest::newRow("object") << QByteArray("{\"message\":\"rate limited\"}");
        QTest::newRow("not games") << QByteArray("[1, \"two\", {\"slug\":\"x\"}]");
    }

    void listMalformed()
    {
        QFETCH(QByteArray, json);
        QVERIFY(!AntiCheatList::fromJson(json));
    }

    void listLoad()
    {
        QTemporaryDir dir;
        const qsizetype builtIn = AntiCheatList::builtIn().size();
        const QString path = dir.filePath(u"anticheat.json"_s);
        // Nothing downloaded: the shipped copy.
        QCOMPARE(AntiCheatList::load(path).size(), builtIn);
        // A downloaded copy is used instead.
        QVERIFY(QFile::copy(detectors(u"awacy-sample.json"_s), path));
        QCOMPARE(AntiCheatList::load(path).size(), 4);
        // One that doesn't load falls back to the shipped copy.
        QVERIFY(QFile::remove(path));
        test::writeFile(path, "not json");
        QCOMPARE(AntiCheatList::load(path).size(), builtIn);
        QVERIFY(AntiCheatList::downloadedPath().endsWith(u"/anticheat.json"_s));
    }

    // --- U5: graphics card vendors ----------------------------------------

    void gpus()
    {
        const GpuVendors both = readGpuVendors(detectors(u"sys-nvidia-amd"_s));
        QVERIFY(both.nvidia);
        QVERIFY(both.amd);
        QVERIFY(!both.intel); // only on a connector and a render node, which don't count
        QVERIFY(both.canUseDlss());

        const GpuVendors amd = readGpuVendors(detectors(u"sys-amd"_s));
        QVERIFY(amd.amd && !amd.nvidia && !amd.intel);
        QVERIFY(!amd.canUseDlss()); // no NVIDIA card: DLSS is skipped

        const GpuVendors intel = readGpuVendors(detectors(u"sys-intel"_s));
        QVERIFY(intel.intel && !intel.canUseDlss());

        // No readable card: nothing is skipped.
        for (const QString &root : {detectors(u"sys-none"_s), detectors(u"no-such-sys"_s)}) {
            const GpuVendors none = readGpuVendors(root);
            QVERIFY(!none.any());
            QVERIFY(none.canUseDlss());
        }
    }

    // --- U6: games Steam is running ---------------------------------------

    void steamRunning_data()
    {
        QTest::addColumn<QString>("log");
        QTest::addColumn<QSet<QString>>("expected");
        // Valheim still running, the game that stopped left out; shortcuts by
        // their app ID (started as a 64-bit game ID, stopped as a negative number).
        QTest::newRow("running") << u"running.txt"_s << ids({u"892970", u"3235063851"});
        QTest::newRow("stopped") << u"stopped.txt"_s << QSet<QString>{};
        // Valheim never stopped before Steam restarted: only the new session counts.
        QTest::newRow("Steam restarted") << u"restarted.txt"_s << ids({u"2806050"});
    }

    void steamRunning()
    {
        QFETCH(QString, log);
        QFETCH(QSet<QString>, expected);
        QCOMPARE(parseSteamRunning(readText(detectors(u"steam-logs/"_s + log))), expected);

        QTemporaryDir root;
        QVERIFY(QDir().mkpath(root.filePath(u"logs"_s)));
        QVERIFY(QFile::copy(detectors(u"steam-logs/"_s + log), root.filePath(u"logs/gameprocess_log.txt"_s)));
        QCOMPARE(readSteamRunning(root.path()), expected);
    }

    void steamRunningLargeLog()
    {
        // The log read from its end: a Steam start far back, and none at all.
        QTemporaryDir root;
        const QString path = root.filePath(u"logs/gameprocess_log.txt"_s);
        QByteArray filler;
        for (int i = 0; i < 20000; ++i)
            filler += "[2026-10-01 10:00:00] SSGL: InternalUpdateClientGame indicates change to games list\n";
        const QByteArray before = "[2026-10-01 09:00:00] AppID 10 adding PID 1 as a tracked process\n";
        const QByteArray start = "\n\n[2026-10-01 09:59:00] Client version: 1788652215\n";
        const QByteArray game = "[2026-10-01 10:00:00] AppID 20 adding PID 2 as a tracked process\n";

        test::writeFile(path, before + start + game + filler);
        QCOMPARE(readSteamRunning(root.path()), ids({u"20"}));

        test::writeFile(path, before + game + filler);
        QCOMPARE(readSteamRunning(root.path()), ids({u"10", u"20"}));

        QCOMPARE(readSteamRunning(root.filePath(u"missing"_s)), QSet<QString>{});
    }

    // --- U3a: launch options that upgrade ---------------------------------

    void readLaunchOptions()
    {
        const QHash<QString, QString> options = readSteamLaunchOptions(detectors(u"steam"_s));
        QVERIFY(options.value(u"3751950"_s).startsWith(u"DXVK_NVAPI_DRS_NGX_DLSS_SR_OVERRIDE"_s));
        QVERIFY(options.value(u"3751950"_s).contains(u"PROTON_DLSS_UPGRADE=1 "_s));
        // Escaped quotes come back as quotes.
        QCOMPARE(options.value(u"892970"_s),
                 u"WINEDLLOVERRIDES=\"winhttp,version=n,b\" \"/home/u/r2modman/web start wrapper.sh\" %command%"_s);
        // Empty in the first account: the second account's.
        QCOMPARE(options.value(u"100"_s), u"PROTON_XESS_UPGRADE=\"2.1\" PROTON_ENABLE_NGX_UPDATER=1 %command%"_s);
        QVERIFY(!options.contains(u"200"_s));
        QVERIFY(readSteamLaunchOptions(detectors(u"no-such-steam"_s)).isEmpty());
    }

    void launchUpgradesFound_data()
    {
        QTest::addColumn<QString>("options");
        QTest::addColumn<QStringList>("variables");
        QTest::newRow("none") << u"DXVK_HDR=1 %command%"_s << QStringList{};
        QTest::newRow("on") << u"PROTON_DLSS_UPGRADE=1 %command%"_s << QStringList{u"PROTON_DLSS_UPGRADE"_s};
        QTest::newRow("a version") << u"PROTON_DLSS_UPGRADE=310.4.0 %command%"_s << QStringList{u"PROTON_DLSS_UPGRADE"_s};
        QTest::newRow("quoted") << u"PROTON_XESS_UPGRADE=\"2.1\" %command%"_s << QStringList{u"PROTON_XESS_UPGRADE"_s};
        QTest::newRow("0 is off") << u"PROTON_DLSS_UPGRADE=0 %command%"_s << QStringList{};
        QTest::newRow("empty is off") << u"PROTON_DLSS_UPGRADE= %command%"_s << QStringList{};
        QTest::newRow("empty quotes are off") << u"PROTON_DLSS_UPGRADE='' %command%"_s << QStringList{};
        QTest::newRow("last one wins") << u"PROTON_DLSS_UPGRADE=1 PROTON_DLSS_UPGRADE=0 %command%"_s << QStringList{};
        QTest::newRow("after %command%: the game's arguments") << u"%command% PROTON_DLSS_UPGRADE=1"_s << QStringList{};
        QTest::newRow("no %command%: the game's arguments") << u"PROTON_DLSS_UPGRADE=1"_s << QStringList{};
        QTest::newRow("inside another value") << u"FOO=\"PROTON_DLSS_UPGRADE=1\" %command%"_s << QStringList{};
        QTest::newRow("before a wrapper") << u"PROTON_FSR4_UPGRADE=1 gamescope -f -- %command% -dx12"_s
                                          << QStringList{u"PROTON_FSR4_UPGRADE"_s};
        QTest::newRow("all") << u"PROTON_ENABLE_NGX_UPDATER=1 PROTON_MLFG_UPGRADE=1 PROTON_FSR4_RDNA3_UPGRADE=1 "
                                "PROTON_FSR4_UPGRADE=1 PROTON_FFX4_UPGRADE=1 PROTON_FFX3_UPGRADE=1 "
                                "PROTON_XESS_UPGRADE=1 PROTON_DLSS_UPGRADE=1 %command%"_s
                             << QStringList{u"PROTON_DLSS_UPGRADE"_s, u"PROTON_XESS_UPGRADE"_s, u"PROTON_FFX3_UPGRADE"_s,
                                            u"PROTON_FFX4_UPGRADE"_s, u"PROTON_FSR4_UPGRADE"_s,
                                            u"PROTON_FSR4_RDNA3_UPGRADE"_s, u"PROTON_MLFG_UPGRADE"_s,
                                            u"PROTON_ENABLE_NGX_UPDATER"_s};
    }

    void launchUpgradesFound()
    {
        QFETCH(QString, options);
        QFETCH(QStringList, variables);
        QStringList found;
        for (const LaunchUpgrade &u : findLaunchUpgrades(options, u"GE-Proton10-26"_s))
            found << u.variable;
        QCOMPARE(found, variables);
    }

    void launchUpgradeSelectors()
    {
        const auto all = findLaunchUpgrades(u"PROTON_DLSS_UPGRADE=1 PROTON_XESS_UPGRADE=1 PROTON_FFX4_UPGRADE=1 "
                                            "PROTON_ENABLE_NGX_UPDATER=1 %command%"_s,
                                            u"Steam default"_s);
        QCOMPARE(all.size(), 4);
        QCOMPARE(all.at(0).selectors, (QStringList{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s}));
        QCOMPARE(all.at(1).selectors, (QStringList{u"XeSS"_s, u"XeSS FG"_s}));
        QCOMPARE(all.at(2).selectors, QStringList{u"FSR"_s});
        QCOMPARE(all.at(3).selectors, (QStringList{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s}));
    }

    void launchUpgradeEffect_data()
    {
        QTest::addColumn<QString>("compatTool");
        QTest::addColumn<bool>("protonUpgrades");
        QTest::newRow("GE-Proton") << u"GE-Proton10-26"_s << true;
        QTest::newRow("Proton-CachyOS") << u"Proton-CachyOS 10.0-20250714"_s << true;
        QTest::newRow("proton-cachyos") << u"proton-cachyos-10.0-20250714-slr-x86_64_v3"_s << true;
        QTest::newRow("Proton-EM") << u"proton-EM-10.0-30"_s << true;
        QTest::newRow("Valve's default") << u"Steam default"_s << false;
        QTest::newRow("Valve's Proton 10") << u"proton_10"_s << false;
        QTest::newRow("Valve's Experimental") << u"proton_experimental"_s << false;
        QTest::newRow("none") << QString() << false;
    }

    void launchUpgradeEffect()
    {
        QFETCH(QString, compatTool);
        QFETCH(bool, protonUpgrades);
        const auto found = findLaunchUpgrades(u"PROTON_DLSS_UPGRADE=1 PROTON_ENABLE_NGX_UPDATER=1 %command%"_s, compatTool);
        QCOMPARE(found.size(), 2);
        QCOMPARE(found.at(0).hasEffect, protonUpgrades);
        QVERIFY(found.at(1).hasEffect); // NVIDIA's driver: any Proton
    }

    void launchUpgradeTexts()
    {
        // Spec 07 verification 6: GE-Proton...
        const auto ge = findLaunchUpgrades(u"PROTON_DLSS_UPGRADE=1 PROTON_XESS_UPGRADE=1 PROTON_FSR4_UPGRADE=1 %command%"_s,
                                           u"GE-Proton10-26"_s);
        QCOMPARE(ge.size(), 3);
        QCOMPARE(launchUpgradeText(ge.at(0), u"DLSS FG"_s),
                 u"Proton replaces DLSS when the game starts (PROTON_DLSS_UPGRADE); this choice has no effect while that option is set."_s);
        QCOMPARE(launchUpgradeText(ge.at(1), u"XeSS FG"_s),
                 u"Proton replaces XeSS when the game starts (PROTON_XESS_UPGRADE); this choice has no effect while that option is set."_s);
        QCOMPARE(launchUpgradeText(ge.at(2), u"FSR"_s),
                 u"Proton replaces FSR when the game starts (PROTON_FSR4_UPGRADE); this choice has no effect while that option is set."_s);

        // ...and Valve's Proton, as Assassin's Creed Black Flag Resynced is set up.
        const QString acbf = readSteamLaunchOptions(detectors(u"steam"_s)).value(u"3751950"_s);
        const auto valve = findLaunchUpgrades(acbf, u"Steam default"_s);
        QCOMPARE(valve.size(), 1);
        QVERIFY(!valve.at(0).hasEffect);
        QCOMPARE(launchUpgradeText(valve.at(0), u"DLSS"_s), u"PROTON_DLSS_UPGRADE has no effect on Valve's Proton."_s);

        const auto ngx = findLaunchUpgrades(u"PROTON_ENABLE_NGX_UPDATER=1 %command%"_s, u"proton_10"_s);
        QCOMPARE(ngx.size(), 1);
        QCOMPARE(launchUpgradeText(ngx.at(0), u"DLSS RR"_s),
                 u"NVIDIA's driver replaces DLSS when the game starts (PROTON_ENABLE_NGX_UPDATER); this choice has no effect while that option is set."_s);
    }
};

QTEST_GUILESS_MAIN(TestDetectors)
#include "tst_detectors.moc"
