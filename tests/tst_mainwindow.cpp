// The main window against the fixture home (spec 04 items 1, 2, 9-11, 16; verification 5).

#include "AppSettings.h"
#include "GamePanel.h"
#include "GamesModel.h"
#include "GamesTab.h"
#include "Log.h"
#include "LogModel.h"
#include "LogTab.h"
#include "MainWindow.h"
#include "ScanController.h"
#include "TestSupport.h"

#include <QAction>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>

using namespace Qt::StringLiterals;
using namespace ssu;

class TestMainWindow : public QObject {
    Q_OBJECT
private:
    QTemporaryDir m_dir;
    AppPaths m_paths;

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
                   .data = m_dir.filePath(u"data"_s)};
    }

    // Items 1, 2, 9-11 (verification 5): nothing read before Update All; then the scan, saved and shown at start.
    void firstLaunchAndScan()
    {
        LogModel log(m_dir.filePath(u"data/log.jsonl"_s));
        installLogHandler(&log);
        {
            MainWindow w(m_paths, &log);
            QCOMPARE(w.tabs()->currentIndex(), int(MainWindow::SettingsTabIndex)); // first launch
            QCOMPARE(w.scanner()->scansStarted(), 0);                           // no permission yet
            QCOMPARE(w.gamesModel()->rowCount(), 0);
            QVERIFY(!QFile::exists(m_paths.data + u"/last-scan.json"_s));
            QVERIFY(!w.gamesTab()->placeholder()->isHidden());
            QVERIFY(w.gamesTab()->placeholder()->text().startsWith(u"No games scanned yet"_s));

            QSignalSpy finished(w.scanner(), &ScanController::finished);
            w.gamesTab()->updateAllButton()->click();
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled()); // disabled while it runs
            QVERIFY(!w.gamesTab()->scanAction()->isEnabled());
            QVERIFY(finished.wait(10000));
            QVERIFY(w.gamesTab()->updateAllButton()->isEnabled());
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
            MainWindow w(m_paths, &log);
            QCOMPARE(w.tabs()->currentIndex(), int(MainWindow::GamesTabIndex));
            QCOMPARE(w.scanner()->scansStarted(), 0);
            QCOMPARE(shownGames(w), (QStringList{u"Alpha Strike"_s, u"Bravo Racing"_s}));
            QVERIFY(!w.gamesModel()->installStateChecked());
            QCOMPARE(w.gamesModel()->index(1, GamesModel::statusColumn()).data().toString(), QString());
            w.gamesTab()->panel()->showGame(w.gamesModel()->games().at(1), false);
            QCOMPARE(w.gamesTab()->panel()->fact(u"State:"_s), u"Not checked since the last scan"_s);

            // Update All runs only the tasks ticked Manual.
            w.settings()->setScanManual(false);
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled());
            w.updateAll();
            QCOMPARE(w.scanner()->scansStarted(), 0);
            // The individual task bypasses Update All inclusion, but is disabled while scanning.
            QVERIFY(w.gamesTab()->scanAction()->isEnabled());
            QSignalSpy finished(w.scanner(), &ScanController::finished);
            w.gamesTab()->scanAction()->trigger();
            QCOMPARE(w.scanner()->scansStarted(), 1);
            QVERIFY(!w.gamesTab()->scanAction()->isEnabled());
            QVERIFY(finished.wait(10000));
            QVERIFY(w.gamesTab()->scanAction()->isEnabled());
            QVERIFY(!w.gamesTab()->updateAllButton()->isEnabled());
            w.settings()->setScanManual(true);
        }
        installLogHandler(nullptr);
    }

    // Item 16: a mark on the Log tab while warnings are unread; opening the tab clears it.
    void logMark()
    {
        LogModel log(m_dir.filePath(u"data/log2.jsonl"_s));
        installLogHandler(&log);
        MainWindow w(m_paths, &log);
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
};

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
