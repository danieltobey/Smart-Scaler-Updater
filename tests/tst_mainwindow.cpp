// The main window against the fixture home (spec 04 items 1, 2, 9-11, 16;
// verification 5; spec 05 items 10, 12; spec 07 U1, U4, U6, U10). The network
// is replaced by a stand-in that is always offline and counts what was asked;
// the graphics cards are a fake /sys folder.

#include "AppSettings.h"
#include "ChoiceController.h"
#include "FakeGitHub.h"
#include "GamePanel.h"
#include "GamesModel.h"
#include "GamesTab.h"
#include "LibraryController.h"
#include "Log.h"
#include "LogModel.h"
#include "LogTab.h"
#include "MainWindow.h"
#include "ScanController.h"
#include "TestSupport.h"
#include "UpgradeController.h"
#include "VersionSelector.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabWidget>
#include <QToolButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>
#include <QTreeWidget>

#include <atomic>

using namespace Qt::StringLiterals;
using namespace ssu;

namespace {

class OfflineHttp : public Http {
public:
    explicit OfflineHttp(std::atomic<int> &requests) : m_requests(requests) {}
    HttpReply get(const QUrl &, const QByteArray &) override { return offline(); }
    HttpReply download(const QUrl &, QIODevice *, const std::function<void(qint64)> &) override { return offline(); }

private:
    HttpReply offline()
    {
        ++m_requests;
        HttpReply r;
        r.error = u"offline"_s;
        return r;
    }
    std::atomic<int> &m_requests;
};

} // namespace

class TestMainWindow : public QObject {
    Q_OBJECT
private:
    QTemporaryDir m_dir;
    AppPaths m_paths;
    std::atomic<int> m_requests = 0;

    LibraryDownloader::HttpFactory offline()
    {
        return [this] { return std::make_unique<OfflineHttp>(m_requests); };
    }

    // A downloaded anti-cheat list (spec 07 U4.2) without the fixture games:
    // the shipped one lists app IDs 10 and 20 (Counter-Strike and Team
    // Fortress Classic, VAC), which the fixture games borrow.
    static void writeAntiCheatList(const QString &data)
    {
        test::writeFile(data + u'/' + QFileInfo(AntiCheatList::downloadedPath()).fileName(),
                        "[{\"name\": \"Some Other Game\", \"steam\": \"999999\", \"anticheats\": [\"BattlEye\"]}]");
    }

    QStringList shownGames(MainWindow &w)
    {
        QStringList out;
        const QAbstractItemModel *m = w.gamesTab()->view()->model();
        for (int r = 0; r < m->rowCount(); ++r)
            out << m->index(r, 0).data().toString();
        return out;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        const QString home = QFileInfo(m_dir.path()).canonicalFilePath() + u"/home"_s;
        test::buildFixtureHome(home);
        m_paths = {.home = home,
                   .settings = m_dir.filePath(u"config/settings.ini"_s),
                   .data = m_dir.filePath(u"data"_s),
                   .sys = m_dir.filePath(u"sys"_s)};
        test::writeFile(m_paths.sys + u"/class/drm/card1/device/vendor"_s, "0x10de\n"); // an NVIDIA card
        writeAntiCheatList(m_paths.data);
    }

    // Items 1, 2, 9-11 (verification 5): nothing read before Update All; then the scan, saved and shown at start.
    void firstLaunchAndScan()
    {
        LogModel log(m_dir.filePath(u"data/log.jsonl"_s));
        installLogHandler(&log);
        {
            MainWindow w(m_paths, &log, offline());
            QCOMPARE(w.tabs()->currentIndex(), int(MainWindow::SettingsTabIndex)); // first launch
            QCOMPARE(w.scanner()->scansStarted(), 0);                           // no permission yet
            QCOMPARE(w.gamesModel()->rowCount(), 0);
            QVERIFY(!QFile::exists(m_paths.data + u"/last-scan.json"_s));
            QVERIFY(!w.gamesTab()->placeholder()->isHidden());
            QVERIFY(w.gamesTab()->placeholder()->text().startsWith(u"No games scanned yet"_s));

            QSignalSpy finished(w.scanner(), &ScanController::finished);
            QSignalSpy downloaded(w.libraries(), &LibraryController::finished);
            QSignalSpy upgraded(w.upgrader(), &UpgradeController::finished);
            QStringList order; // the tasks run one at a time, in this order (spec 07 U1)
            connect(w.scanner(), &ScanController::started, this, [&] { order << u"scan"_s; });
            connect(w.libraries(), &LibraryController::started, this, [&] { order << u"download"_s; });
            connect(w.upgrader(), &UpgradeController::started, this, [&] {
                QVERIFY(!w.libraries()->isRunning());
                order << u"upgrade"_s;
            });
            QCOMPARE(m_requests, 0); // no network before Update All (spec 05 item 10)
            w.gamesTab()->updateAllButton()->click();
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled()); // disabled while it runs
            QVERIFY(!w.gamesTab()->scanAction()->isEnabled());
            QVERIFY(finished.wait(10000));
            // Then Download newer libraries, with the scan's result: NVIDIA and
            // Intel are asked (the games have DLSS and XeSS), and are offline;
            // then their release lists (spec 06 V2), offline too.
            QVERIFY(downloaded.wait(10000));
            QCOMPARE(m_requests, 4);
            // Then Upgrade games, with nothing newer stored: no request, nothing to do.
            QVERIFY(upgraded.size() == 1 || upgraded.wait(10000));
            QCOMPARE(m_requests, 4);
            QCOMPARE(order, (QStringList{u"scan"_s, u"download"_s, u"upgrade"_s}));
            QVERIFY(w.gamesTab()->statusLabel()->text().endsWith(u"2 games with libraries. All games are up to date"_s));
            QVERIFY(w.gamesTab()->updateAllButton()->isEnabled());
            QVERIFY(w.gamesTab()->downloadAction()->isEnabled());
            QCOMPARE(w.scanner()->scansStarted(), 1);
            QCOMPARE(shownGames(w), (QStringList{u"Alpha Strike"_s, u"Bravo Racing"_s}));
            QVERIFY(w.gamesTab()->placeholder()->isHidden());
            QVERIFY(QFile::exists(m_paths.data + u"/last-scan.json"_s));
            QVERIFY(QFile::exists(m_paths.data + u"/libraries.json"_s));
            QCOMPARE(w.gamesModel()->index(1, GamesModel::statusColumn()).data().toString(),
                     u"Update pending"_s); // Bravo, StateFlags 6
            w.gamesTab()->panel()->showGame(w.gamesModel()->games().at(1), true);
            QCOMPARE(w.gamesTab()->panel()->fact(u"State:"_s), u"Update pending"_s);
            w.close();
        }
        {
            // Restart: the saved scan at once, on the Games tab, still nothing read.
            MainWindow w(m_paths, &log, offline());
            QCOMPARE(w.tabs()->currentIndex(), int(MainWindow::GamesTabIndex));
            QCOMPARE(w.scanner()->scansStarted(), 0);
            QCOMPARE(shownGames(w), (QStringList{u"Alpha Strike"_s, u"Bravo Racing"_s}));
            QVERIFY(!w.gamesModel()->installStateChecked());
            QCOMPARE(w.gamesModel()->index(1, GamesModel::statusColumn()).data().toString(), QString());
            w.gamesTab()->panel()->showGame(w.gamesModel()->games().at(1), false);
            QCOMPARE(w.gamesTab()->panel()->fact(u"State:"_s), u"Not checked since the last scan"_s);

            // Update All runs only the tasks ticked.
            w.settings()->setScanManual(false);
            QVERIFY(w.gamesTab()->updateAllButton()->isEnabled()); // the download is still ticked
            w.settings()->setDownloadManual(false);
            QVERIFY(w.gamesTab()->updateAllButton()->isEnabled()); // Upgrade games is still ticked
            const int requestsBefore = m_requests;
            QSignalSpy upgraded(w.upgrader(), &UpgradeController::finished);
            w.updateAll(); // Upgrade games alone, on the games last scanned
            QVERIFY(w.upgrader()->isRunning() || upgraded.size() == 1);
            QVERIFY(upgraded.size() == 1 || upgraded.wait(10000));
            w.settings()->setUpgradeManual(false);
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled());
            QVERIFY(w.gamesTab()->updateAllButton()->toolTip().startsWith(u"No tasks are included in Update All"_s));
            w.updateAll();
            QCOMPARE(w.scanner()->scansStarted(), 0);
            QCOMPARE(m_requests, requestsBefore);
            QVERIFY(!w.libraries()->isRunning());
            QVERIFY(!w.upgrader()->isRunning());
            QCOMPARE(upgraded.size(), 1);
            // The individual task bypasses Update All inclusion, but is disabled while scanning.
            QVERIFY(w.gamesTab()->scanAction()->isEnabled());
            QSignalSpy finished(w.scanner(), &ScanController::finished);
            w.gamesTab()->scanAction()->trigger();
            QCOMPARE(w.scanner()->scansStarted(), 1);
            QVERIFY(!w.gamesTab()->scanAction()->isEnabled());
            QVERIFY(finished.wait(10000));
            QVERIFY(w.gamesTab()->scanAction()->isEnabled());
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled());
            QVERIFY(!w.upgrader()->isRunning()); // the menu's scan is the scan alone
            w.settings()->setScanManual(true);
            w.settings()->setDownloadManual(true);
            w.settings()->setUpgradeManual(true);
        }
        installLogHandler(nullptr);
    }

    // Spec 06 V1: a table layout saved with the old seven library columns
    // (FSR FG) is dropped rather than hiding the wrong column; the new one is kept.
    void oldHeaderState()
    {
        AppPaths paths = m_paths;
        paths.settings = m_dir.filePath(u"config/header.ini"_s);
        {
            QStandardItemModel old(0, 10); // Game, Launcher, 7 library columns, Status
            QHeaderView header(Qt::Horizontal);
            header.setModel(&old);
            header.setSectionHidden(6, true); // FSR FG, where XeSS is now
            AppSettings settings(paths.settings);
            settings.setState(u"gamesHeader"_s, header.saveState());
        }
        LogModel log(m_dir.filePath(u"data/log5.jsonl"_s));
        const int xess = GamesModel::libraryColumn(int(Catalogue::columns().indexOf(u"XeSS"_s)));
        QCOMPARE(xess, 6);
        {
            MainWindow w(paths, &log, offline());
            QHeaderView *header = w.gamesTab()->view()->header();
            QCOMPARE(header->count(), GamesModel::columnTotal());
            QVERIFY(!header->isSectionHidden(xess));
            header->setSectionHidden(GamesModel::libraryColumn(0), true); // DLSS
            w.close();
        }
        MainWindow w(paths, &log, offline());
        QHeaderView *header = w.gamesTab()->view()->header();
        QVERIFY(header->isSectionHidden(GamesModel::libraryColumn(0)));
        QVERIFY(!header->isSectionHidden(xess));
        w.close();
    }

    // Spec 05 item 12: the game panel shows the newest stored version beside a
    // library when it is newer than the game's.
    void newestInPanel()
    {
        LogModel log(m_dir.filePath(u"data/log3.jsonl"_s));
        {
            LibraryStore store(m_paths.data + u"/libraries"_s);
            QVERIFY(store.load());
            QTemporaryDir incoming;
            test::writeDll(incoming.filePath(u"x"_s), test::ver(310, 10, 0, 0));
            QVERIFY(store.add({u"nvngx_dlss.dll"_s, test::ver(310, 10, 0, 0), u"0"_s, 0, u"NVIDIA/DLSS"_s, u"v310.10.0"_s,
                               false, {}},
                              incoming.filePath(u"x"_s)));
        }
        MainWindow w(m_paths, &log, offline());
        GamePanel *panel = w.gamesTab()->panel();
        const QList<ScannedGame> &games = w.gamesModel()->games();
        QVERIFY2(games.size() > 1, "needs the scan saved by firstLaunchAndScan");
        auto find = [&](const QString &name) {
            return *std::ranges::find_if(games, [&](const ScannedGame &g) { return g.game.name == name; });
        };
        panel->showGame(find(u"Alpha Strike"_s), false); // DLSS 310.9.1
        QVERIFY(!panel->files()->isColumnHidden(GamePanel::FileNewest));
        QCOMPARE(panel->files()->topLevelItem(0)->child(0)->text(GamePanel::FileNewest), u"310.10.0"_s);
        panel->showGame(find(u"Bravo Racing"_s), false); // XeSS: nothing newer stored
        QVERIFY(panel->files()->isColumnHidden(GamePanel::FileNewest));
    }

    // Item 16: a mark on the Log tab while warnings are unread; opening the tab clears it.
    void logMark()
    {
        LogModel log(m_dir.filePath(u"data/log2.jsonl"_s));
        installLogHandler(&log);
        MainWindow w(m_paths, &log, offline());
        w.tabs()->setCurrentIndex(MainWindow::GamesTabIndex);
        QSignalSpy added(&log, &LogModel::entryAdded);
        qCWarning(lcLibraries) << "something odd";
        QVERIFY(added.wait());
        QVERIFY(!w.tabs()->tabIcon(MainWindow::LogTabIndex).isNull() || !w.tabs()->tabToolTip(MainWindow::LogTabIndex).isEmpty());
        w.tabs()->setCurrentIndex(MainWindow::LogTabIndex);
        QVERIFY(w.tabs()->tabToolTip(MainWindow::LogTabIndex).isEmpty());
        QVERIFY(w.tabs()->tabIcon(MainWindow::LogTabIndex).isNull());

        // An important message appears in the Important area with its buttons.
        {
            const LogScope scope(u"Alpha Strike"_s, u"/somewhere"_s, LogScope::Important);
            qCWarning(lcLibraries) << "Version went down";
        }
        QVERIFY(added.wait());
        QCOMPARE(w.logTab()->importantCount(), 1);
        installLogHandler(nullptr);
    }

    // Spec 06: a pick made while a scan runs waits for it, then runs on the
    // games the scan found; nothing else starts while it runs.
    void pickHeldBehindScan()
    {
        LogModel log(m_dir.filePath(u"data/log5.jsonl"_s));
        MainWindow w(m_paths, &log, offline());
        const QModelIndex alpha = w.gamesModel()->index(0, 0);
        QCOMPARE(alpha.data().toString(), u"Alpha Strike"_s);
        const ScannedGame game = *w.gamesModel()->game(alpha);
        const QString key = gameKey(game.game);

        QSignalSpy scanned(w.scanner(), &ScanController::finished);
        QSignalSpy applied(w.choices(), &ChoiceController::finished);
        w.runScan();
        QVERIFY(w.scanner()->isRunning());
        w.pickVersion(game.game.folder, u"DLSS"_s, VersionChoice::original());
        QVERIFY(w.choices()->hasQueued());
        QVERIFY(!w.choices()->isRunning());
        QCOMPARE(w.choices()->choices().choice(key, u"DLSS"_s), VersionChoice::original()); // saved at once
        QVERIFY(scanned.wait(10000));
        QVERIFY(w.choices()->isRunning() || applied.size() == 1);
        if (applied.isEmpty()) {
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled());
            QVERIFY(applied.wait(10000));
        }
        QVERIFY(!w.choices()->hasQueued());
        QVERIFY(w.gamesTab()->updateAllButton()->isEnabled());
        w.choices()->choices().setChoice(key, u"DLSS"_s, VersionChoice::latest());
    }

    // Spec 05 S7: percentage, every megabyte, the full total once done.
    void downloadProgress()
    {
        constexpr qint64 MB = 1000 * 1000;
        QCOMPARE(downloadProgressText(u"libraries"_s, 119 * MB, 291 * MB), u"Downloading libraries… 40% (119 of 291 MB)"_s);
        QCOMPARE(downloadProgressText(u"libraries"_s, 111 * MB, 291 * MB), u"Downloading libraries… 38% (111 of 291 MB)"_s);
        QCOMPARE(downloadProgressText(u"libraries"_s, 291 * MB, 291 * MB), u"Downloading libraries… 100% (291 of 291 MB)"_s);
        QCOMPARE(downloadProgressText(u"DLSS 310.4.0"_s, 2 * MB, 4 * MB), u"Downloading DLSS 310.4.0… 50%"_s);
        QCOMPARE(downloadProgressText(u"libraries"_s, 0, 0), u"Downloading libraries…"_s);

        // At most one update a second, but the first and the finished one always.
        ProgressThrottle throttle;
        QVERIFY(throttle.due(1 * MB, 291 * MB));
        QVERIFY(!throttle.due(2 * MB, 291 * MB));
        QVERIFY(throttle.due(291 * MB, 291 * MB));
        QTest::qWait(1050);
        QVERIFY(throttle.due(3 * MB, 291 * MB));
    }

    // Spec 06 V3, V4: a pick and a note made in the game panel reach the game's choices.
    void pickFromPanel()
    {
        LogModel log(m_dir.filePath(u"data/log6.jsonl"_s));
        MainWindow w(m_paths, &log, offline());
        const ScannedGame game = *w.gamesModel()->game(w.gamesModel()->index(0, 0));
        const QString key = gameKey(game.game);
        w.gamesTab()->openGame(game.game.folder);
        VersionSelector *dlss = w.gamesTab()->panel()->selector(u"DLSS"_s);
        QVERIFY(dlss);
        const QList<SelectorEntry> entries = dlss->row().entries;
        QCOMPARE(entries.first().kind, SelectorEntry::Latest);
        const auto original = std::ranges::find_if(entries, [](const SelectorEntry &e) {
            return e.choice() == VersionChoice::original();
        });
        QVERIFY(original != entries.end());

        QSignalSpy applied(w.choices(), &ChoiceController::finished);
        const int index = int(original - entries.begin());
        dlss->combo()->setCurrentIndex(index);
        Q_EMIT dlss->combo()->activated(index); // as a user's pick
        QCOMPARE(w.choices()->choices().choice(key, u"DLSS"_s), VersionChoice::original());
        QVERIFY(applied.size() == 1 || applied.wait(10000));

        dlss = w.gamesTab()->panel()->selector(u"DLSS"_s); // the panel may have rebuilt it
        QVERIFY(dlss);
        QCOMPARE(dlss->combo()->currentIndex(), index);
        if (original->version) {
            QTest::keyClicks(dlss->note(), u"crisp"_s);
            QCOMPARE(w.choices()->choices().note(key, u"DLSS"_s, *original->version), u"crisp"_s);
            w.choices()->choices().setNote(key, u"DLSS"_s, *original->version, {});
        }
        w.choices()->choices().setChoice(key, u"DLSS"_s, VersionChoice::latest());
    }

    // Spec 07 U1, U3a, U4, U6, U10: Upgrade games from the arrow menu and from
    // Update All, on a fixture home of its own: left on Original for its
    // anti-cheat until Latest is picked, waiting while Steam runs the game, then upgraded and
    // shown fresh; launch options read only by a scan.
    void upgradeGames()
    {
        const QString home = QFileInfo(m_dir.path()).canonicalFilePath() + u"/home-upgrade"_s;
        test::buildFixtureHome(home);
        const AppPaths paths{.home = home,
                             .settings = m_dir.filePath(u"config/upgrade.ini"_s),
                             .data = m_dir.filePath(u"data-upgrade"_s),
                             .sys = m_paths.sys};
        const QString steam = home + u"/.local/share/Steam"_s;
        const QString alphaFolder = steam + u"/steamapps/common/Alpha Strike"_s;
        const QString alphaDll = alphaFolder + u"/nvngx_dlss.dll"_s;
        const QString alphaKey = u"steam:10"_s;
        writeAntiCheatList(paths.data);
        test::writeFile(alphaFolder + u"/EasyAntiCheat/EasyAntiCheat_EOS_Setup.exe"_s, "MZ");
        // Alpha Strike runs on GE-Proton (fixture config.vdf), where Proton's own upgrade works.
        test::writeFile(steam + u"/userdata/35478563/config/localconfig.vdf"_s,
                        "\"UserLocalConfigStore\"\n{\n\t\"Software\"\n\t{\n\t\t\"Valve\"\n\t\t{\n\t\t\t\"Steam\"\n"
                        "\t\t\t{\n\t\t\t\t\"apps\"\n\t\t\t\t{\n\t\t\t\t\t\"10\"\n\t\t\t\t\t{\n"
                        "\t\t\t\t\t\t\"LaunchOptions\"\t\t\"PROTON_DLSS_UPGRADE=1 %command%\"\n"
                        "\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n");
        // A newer DLSS in the library store.
        const QByteArray stocked = test::makePe(test::ver(310, 10, 0, 0)) + "stocked";
        {
            LibraryStore store(paths.data + u"/libraries"_s);
            store.load();
            test::writeFile(m_dir.filePath(u"incoming.dll"_s), stocked);
            StoredLibrary e;
            e.name = u"nvngx_dlss.dll"_s;
            e.version = test::ver(310, 10, 0, 0);
            e.size = stocked.size();
            e.repository = u"NVIDIA/DLSS"_s;
            e.tag = u"v310.10.0"_s;
            QString error;
            QVERIFY2(store.add(e, m_dir.filePath(u"incoming.dll"_s), &error), qPrintable(error));
        }
        const QByteArray original = test::readFile(alphaDll);
        const QString dlssNote = u"Proton replaces DLSS when the game starts (PROTON_DLSS_UPGRADE); this choice has no "
                                 "effect while that option is set."_s;

        LogModel log(m_dir.filePath(u"data-upgrade/log.jsonl"_s));
        {
            MainWindow w(paths, &log, offline());
            QCOMPARE(w.gamesTab()->upgradeAction()->text(), u"Upgrade games"_s);
            const auto status = [&] {
                return w.gamesModel()->index(w.gamesModel()->indexOfFolder(alphaFolder).row(), GamesModel::statusColumn())
                    .data()
                    .toString();
            };

            // Update All without the download (no network): the scan, then Upgrade games.
            w.settings()->setDownloadManual(false);
            QSignalSpy upgraded(w.upgrader(), &UpgradeController::finished);
            QSignalSpy progress(w.upgrader(), &UpgradeController::progress);
            QStringList order;
            connect(w.scanner(), &ScanController::started, this, [&] { order << u"scan"_s; });
            connect(w.libraries(), &LibraryController::started, this, [&] { order << u"download"_s; });
            connect(w.upgrader(), &UpgradeController::started, this, [&] { order << u"upgrade"_s; });
            w.updateAll();
            QVERIFY(upgraded.wait(20000));
            QCOMPARE(order, (QStringList{u"scan"_s, u"upgrade"_s}));
            QCOMPARE(progress.last().at(0).toInt(), 2); // "Upgrading games… 2 of 2"
            QCOMPARE(progress.last().at(1).toInt(), 2);
            QCOMPARE(upgradeProgressText(1, 2), u"Upgrading games… 1 of 2"_s);

            // Anti-cheat: left alone, and said so in the table and the panel.
            QCOMPARE(test::readFile(alphaDll), original);
            QCOMPARE(status(), u"Skipped: anti-cheat"_s);
            w.gamesTab()->openGame(alphaFolder);
            GamePanel *panel = w.gamesTab()->panel();
            QVERIFY(panel->antiCheatLabel()->isVisibleTo(panel));
            QVERIFY(panel->antiCheatLabel()->text().startsWith(u"Easy Anti-Cheat: upgrading may stop"_s));
            QVERIFY(panel->antiCheatLabel()->text().endsWith(u"Pick Latest to upgrade it anyway."_s));
            QCOMPARE(w.choices()->choices().choice(alphaKey, u"DLSS"_s), VersionChoice::original());
            // The launch options the scan read.
            QVERIFY(panel->selector(u"DLSS"_s));
            QCOMPARE(panel->selector(u"DLSS"_s)->row().notes, QStringList{dlssNote});

            // The user sets it to Latest (saved as a pick saves it; applying it
            // is left to Upgrade games here, to see it wait).
            w.choices()->choices().setChoice(alphaKey, u"DLSS"_s, VersionChoice::latest());

            // Steam runs the game: it waits.
            test::writeFile(steam + u"/logs/gameprocess_log.txt"_s,
                            "[2026-10-07 20:00:00] AppID 10 adding PID 4242 as a tracked process "
                            "\"/games/Alpha Strike/alpha.exe\"\n");
            QVERIFY(w.gamesTab()->upgradeAction()->isEnabled());
            w.gamesTab()->upgradeAction()->trigger();
            QVERIFY(!w.gamesTab()->upgradeAction()->isEnabled()); // one task at a time
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled());
            QVERIFY(upgraded.wait(20000));
            QCOMPARE(test::readFile(alphaDll), original);
            QCOMPARE(status(), u"Waiting until the game closes"_s);

            // Closed: upgraded, and shown fresh in the table, the panel and the saved scan.
            test::writeFile(steam + u"/logs/gameprocess_log.txt"_s,
                            "[2026-10-07 20:00:00] AppID 10 adding PID 4242 as a tracked process "
                            "\"/games/Alpha Strike/alpha.exe\"\n[2026-10-07 20:30:00] Remove 10 from running list\n");
            w.gamesTab()->upgradeAction()->trigger();
            QVERIFY(upgraded.wait(20000));
            QCOMPARE(test::readFile(alphaDll), stocked);
            QCOMPARE(status(), QString());
            const int dlssColumn = GamesModel::libraryColumn(int(Catalogue::columns().indexOf(u"DLSS"_s)));
            QCOMPARE(w.gamesModel()->index(w.gamesModel()->indexOfFolder(alphaFolder).row(), dlssColumn).data().toString(),
                     u"310.10.0"_s);
            const auto results = upgraded.last().first().value<QList<GameUpgradeResult>>();
            QVERIFY(w.gamesTab()->statusLabel()->text().endsWith(upgradeSummaryText(results)));
            QVERIFY(upgradeSummaryText(results).startsWith(u"Upgraded 1 game"_s));
            QVERIFY(panel->antiCheatLabel()->text().endsWith(u"account banned."_s)); // on Latest: only the warning
            const std::optional<LastScan> saved = LastScan::load(paths.data + u"/last-scan.json"_s, Catalogue::builtIn());
            QVERIFY(saved);
            const auto alpha = std::ranges::find_if(saved->games, [&](const ScannedGame &g) {
                return g.game.folder == alphaFolder;
            });
            QVERIFY(alpha != saved->games.end());
            QCOMPARE(alpha->libraries.files.first().version, test::ver(310, 10, 0, 0));
            QCOMPARE(alpha->libraries.antiCheatFiles, QStringList{u"Easy Anti-Cheat"_s});
            w.close();
        }
        // An even newer DLSS, for the run on the saved scan below.
        const QByteArray newer = test::makePe(test::ver(310, 11, 0, 0)) + "newer";
        {
            LibraryStore store(paths.data + u"/libraries"_s);
            store.load();
            test::writeFile(m_dir.filePath(u"incoming.dll"_s), newer);
            StoredLibrary e;
            e.name = u"nvngx_dlss.dll"_s;
            e.version = test::ver(310, 11, 0, 0);
            e.size = newer.size();
            e.repository = u"NVIDIA/DLSS"_s;
            e.tag = u"v310.11.0"_s;
            QString error;
            QVERIFY2(store.add(e, m_dir.filePath(u"incoming.dll"_s), &error), qPrintable(error));
        }
        {
            // Restart: the saved scan's anti-cheat, but no launch options until a scan reads them (D13).
            MainWindow w(paths, &log, offline());
            w.gamesTab()->openGame(alphaFolder);
            GamePanel *panel = w.gamesTab()->panel();
            QVERIFY(panel->antiCheatLabel()->isVisibleTo(panel));
            QVERIFY(panel->antiCheatLabel()->text().endsWith(u"account banned."_s));
            QVERIFY(panel->selector(u"DLSS"_s));
            QVERIFY(panel->selector(u"DLSS"_s)->row().notes.isEmpty());
            QCOMPARE(w.scanner()->scansStarted(), 0);
            const QModelIndex alphaStatus = w.gamesModel()->index(w.gamesModel()->indexOfFolder(alphaFolder).row(),
                                                                  GamesModel::statusColumn());
            QCOMPARE(alphaStatus.data().toString(), u"Upgrade available"_s);

            // U6: Upgrade games alone runs on the saved scan, whose install state
            // isn't known; Steam's manifest says it is updating the game now: it waits.
            const QString manifest = steam + u"/steamapps/appmanifest_10.acf"_s;
            const QByteArray installed = test::readFile(manifest);
            QByteArray updating = installed;
            updating.replace("\"StateFlags\"\t\t\"4\"", "\"StateFlags\"\t\t\"1026\"");
            QVERIFY(updating != installed);
            test::writeFile(manifest, updating);
            QSignalSpy upgraded(w.upgrader(), &UpgradeController::finished);
            w.gamesTab()->upgradeAction()->trigger();
            QVERIFY(upgraded.wait(20000));
            const auto waited = upgraded.last().first().value<QList<GameUpgradeResult>>();
            const auto alphaResult = std::ranges::find_if(waited, [&](const GameUpgradeResult &r) {
                return r.folder == alphaFolder;
            });
            QVERIFY(alphaResult != waited.end());
            QCOMPARE(alphaResult->outcome, GameUpgradeResult::Waiting);
            QCOMPARE(test::readFile(alphaDll), stocked);
            QCOMPARE(alphaStatus.data().toString(), u"Waiting until the update has finished"_s);
            QCOMPARE(w.scanner()->scansStarted(), 0);

            // Steam has finished: upgraded.
            test::writeFile(manifest, installed);
            w.gamesTab()->upgradeAction()->trigger();
            QVERIFY(upgraded.wait(20000));
            QCOMPARE(test::readFile(alphaDll), newer);
            QCOMPARE(alphaStatus.data().toString(), QString());
        }
    }
};

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
