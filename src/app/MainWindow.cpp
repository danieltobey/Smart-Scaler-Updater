#include "MainWindow.h"
#include "AppSettings.h"
#include "PortalPaths.h"
#include "ChoiceController.h"
#include "GamesModel.h"
#include "GamesTab.h"
#include "Log.h"
#include "LibraryController.h"
#include "LogModel.h"
#include "LogTab.h"
#include "ScanController.h"
#include "SettingsTab.h"
#include "UpgradeController.h"

#include <QCloseEvent>
#include <QFileInfo>
#include <QLocale>
#include <QPushButton>
#include <QTabWidget>

using namespace Qt::StringLiterals;

namespace ssu {

MainWindow::MainWindow(const AppPaths &paths, LogModel *log, LibraryDownloader::HttpFactory http, QWidget *parent)
    : QMainWindow(parent), m_paths(paths), m_log(log)
{
    setWindowTitle(u"Smart Scaler Updater"_s);
    m_settings = new AppSettings(m_paths.settings, this);
    m_gamesModel = new GamesModel(this);
    const Catalogue &catalogue = Catalogue::builtIn();
    m_scanner = new ScanController(catalogue, m_paths.data + u"/libraries.json"_s, m_paths.data + u"/last-scan.json"_s,
                                   this);

    m_choices = new ChoiceController(m_paths.data, m_scanner->records(), http, officialSources(), this);
    translatePortalPaths();
    m_libraries = new LibraryController(m_paths.data + u"/libraries"_s, std::move(http), this);
    m_libraries->setVendorVersions(&m_choices->vendorVersions());
    // The downloaded anti-cheat list lives beside the window's other data (spec 07 U4.2).
    m_upgrader = new UpgradeController(m_choices, m_scanner->records(), m_paths.home, m_paths.sys,
                                       m_paths.data + u'/' + QFileInfo(AntiCheatList::downloadedPath()).fileName(),
                                       this);
    // On the scan's thread; no other task runs meanwhile.
    m_scanner->setAfterScan([this](QList<ScannedGame> &games, LibraryRecords &records) {
        m_choices->afterScan(games, records);
        // Spec 07: anti-cheat files (U4.1) and Steam's launch options (U3a),
        // read now that the scan has permission. After the choices' pass,
        // which scans changed games again.
        for (ScannedGame &g : games) {
            if (!g.libraries.isEmpty())
                g.libraries.antiCheatFiles = findAntiCheatFiles(g.game.folder);
        }
        m_scanLaunchOptions = readLaunchOptions(m_paths.home);
    });

    // The last scan is shown at once; reading it touches no game folder (W4, item 2).
    if (const std::optional<LastScan> last = LastScan::load(m_paths.data + u"/last-scan.json"_s, catalogue)) {
        m_lastScan = last->time;
        m_gamesModel->setGames(last->games, false);
    }

    m_tabs = new QTabWidget;
    m_tabs->setDocumentMode(true);
    m_games = new GamesTab(m_gamesModel, m_settings);
    m_logTab = new LogTab(m_log);
    m_settingsTab = new SettingsTab(m_settings);
    m_tabs->addTab(m_games, QIcon::fromTheme(u"applications-games"_s), u"Games"_s);
    m_tabs->addTab(m_logTab, u"Log"_s);
    m_tabs->addTab(m_settingsTab, QIcon::fromTheme(u"configure"_s), u"Settings"_s);
    setCentralWidget(m_tabs);
    m_games->setScanned(m_lastScan.isValid());
    m_games->setNewestLibraries(m_libraries->newestStored());
    m_games->setSelectorProvider([this](const ScannedGame &game) {
        QList<SelectorRow> rows = m_choices->rows(game);
        addUpgradeNotes(rows, game, m_upgrader->gpus(), m_launchOptions);
        return rows;
    });
    m_games->setAntiCheatProvider([this](const ScannedGame &game) {
        return GamesTab::AntiCheatNotice{m_upgrader->antiCheats(game), m_upgrader->leftForAntiCheat(game)};
    });

    connect(m_games, &GamesTab::updateAllRequested, this, &MainWindow::updateAll);
    connect(m_games, &GamesTab::openSettingsRequested, this, [this] { m_tabs->setCurrentIndex(SettingsTabIndex); });
    connect(m_games, &GamesTab::runScanRequested, this, &MainWindow::runScan);
    connect(m_games, &GamesTab::downloadRequested, this, &MainWindow::runDownload);
    connect(m_games, &GamesTab::upgradeRequested, this, &MainWindow::runUpgrade);
    connect(m_logTab, &LogTab::openGameRequested, this, &MainWindow::openGame);
    connect(m_scanner, &ScanController::started, this, [this] {
        m_games->setTaskRunning(true);
        updateStatus();
    });
    connect(m_scanner, &ScanController::finished, this, &MainWindow::onScanFinished);
    connect(m_libraries, &LibraryController::started, this, [this] {
        m_games->setTaskRunning(true);
        m_downloadProgress = u"Checking for newer libraries…"_s;
        m_downloadThrottle = {};
        updateStatus();
    });
    connect(m_libraries, &LibraryController::progress, this, [this](qint64 received, qint64 total) {
        if (!m_libraries->isRunning() || (total > 0 && !m_downloadThrottle.due(received, total)))
            return; // a late report after the task ended, or too soon after the last one
        m_downloadProgress = total > 0 ? downloadProgressText(u"libraries"_s, received, total)
                                       : u"Checking for newer libraries…"_s;
        updateStatus();
    });
    connect(m_libraries, &LibraryController::listingVersions, this, [this] {
        if (!m_libraries->isRunning())
            return;
        m_downloadProgress = listingVersionsText();
        updateStatus();
    });
    connect(m_libraries, &LibraryController::finished, this, &MainWindow::onDownloadFinished);
    connect(m_upgrader, &UpgradeController::started, this, [this] {
        m_games->setTaskRunning(true);
        m_upgradeProgress = upgradeProgressText(0, 0);
        updateStatus();
    });
    connect(m_upgrader, &UpgradeController::progress, this, [this](int done, int total) {
        if (!m_upgrader->isRunning())
            return; // a late report after the task ended
        m_upgradeProgress = upgradeProgressText(done, total);
        updateStatus();
    });
    connect(m_upgrader, &UpgradeController::gameUpdated, this, &MainWindow::onGameUpdated);
    connect(m_upgrader, &UpgradeController::finished, this, &MainWindow::onUpgradeFinished);
    connect(m_games, &GamesTab::versionPicked, this, &MainWindow::pickVersion);
    connect(m_games, &GamesTab::noteEdited, this,
            [this](const QString &folder, const QString &selector, const Version &version, const QString &note) {
                if (const ScannedGame *g = m_gamesModel->game(m_gamesModel->indexOfFolder(folder)))
                    m_choices->setNote(*g, selector, version, note);
            });
    connect(m_games, &GamesTab::ratingChanged, this,
            [this](const QString &folder, const QString &selector, const Version &version, Rating rating) {
                if (const ScannedGame *g = m_gamesModel->game(m_gamesModel->indexOfFolder(folder)))
                    m_choices->setRating(*g, selector, version, rating);
            });
    connect(m_choices, &ChoiceController::started, this, [this] {
        m_games->setTaskRunning(true);
        m_choiceProgress = u"Applying…"_s;
        updateStatus();
    });
    connect(m_choices, &ChoiceController::progress, this, [this](const QString &text) {
        if (!m_choices->isRunning())
            return; // a late report after the task ended
        m_choiceProgress = text;
        updateStatus();
    });
    connect(m_choices, &ChoiceController::finished, this, [this] {
        m_choiceProgress.clear();
        m_games->setTaskRunning(false);
        m_games->setNewestLibraries(m_libraries->newestStored());
        updateUpgradeStatuses(); // a pick may lock or free a selector
        updateStatus();
        runQueuedChoices(); // picks made while it ran
    });
    connect(m_choices, &ChoiceController::gameUpdated, this, &MainWindow::onGameUpdated);
    // Queued: the pick that caused it may still be inside the panel's own signal.
    connect(m_choices, &ChoiceController::rowsChanged, m_games, &GamesTab::refreshPanel, Qt::QueuedConnection);
    m_settingsTab->setRestoreCounter([this] { return gamesToRestore(); });
    connect(m_settingsTab, &SettingsTab::restoreAllRequested, this, &MainWindow::restoreAllOriginals);
    connect(m_settings, &AppSettings::discoveryChanged, this, [this] {
        m_settingsChanged = m_lastScan.isValid();
        updateStatus();
    });
    connect(m_settings, &AppSettings::scanManualChanged, this, &MainWindow::updateStatus);
    connect(m_settings, &AppSettings::downloadManualChanged, this, &MainWindow::updateStatus);
    connect(m_settings, &AppSettings::upgradeManualChanged, this, &MainWindow::updateStatus);
    connect(m_log, &LogModel::entryAdded, this, &MainWindow::updateLogMark);
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::updateLogMark);

    // First launch opens on Settings, every later one on Games (spec 01 item 23, W7).
    m_tabs->setCurrentIndex(m_settings->firstLaunch() ? SettingsTabIndex : GamesTabIndex);
    m_settings->setLaunched();
    if (!restoreGeometry(m_settings->state(u"geometry"_s)))
        resize(1100, 650);
    updateUpgradeStatuses();
    updateStatus();
    updateLogMark();
}

MainWindow::~MainWindow()
{
    // The tasks share objects, one task at a time: end the running one first.
    // The scan's thread uses the choices; the choices' and the upgrade's
    // threads use the scan's records; the upgrade's uses the choices.
    delete m_upgrader;
    if (m_choices->isRunning()) {
        delete m_choices;
        m_choices = nullptr;
    }
    delete m_libraries; // its thread refreshes the choices' release lists
    delete m_scanner;
    delete m_choices;
}

void MainWindow::updateAll()
{
    if (taskRunning())
        return;
    // Pressing it is the permission for every task it includes (D13).
    const bool scan = m_settings->scanManual();
    const bool download = m_settings->downloadManual();
    const bool upgrade = m_settings->upgradeManual();
    m_downloadNext = scan && download;
    m_upgradeNext = (scan || download) && upgrade;
    if (scan)
        runScan();
    else if (download)
        runDownload();
    else if (upgrade)
        runUpgrade();
}

void MainWindow::runNextTask()
{
    if (std::exchange(m_downloadNext, false))
        runDownload();
    else if (std::exchange(m_upgradeNext, false))
        runUpgrade();
    else
        runQueuedChoices();
}

void MainWindow::runDownload()
{
    if (taskRunning())
        return;
    m_upgradeSummary.clear();
    m_libraries->start(m_gamesModel->games(), m_choices->versionsInUse(m_gamesModel->games()), m_upgrader->readGpus());
}

void MainWindow::runUpgrade()
{
    if (taskRunning())
        return;
    m_upgradeSummary.clear();
    m_upgrader->start(m_gamesModel->games());
}

void MainWindow::onUpgradeFinished(const QList<GameUpgradeResult> &results)
{
    m_upgradeProgress.clear();
    m_upgradeSummary = upgradeSummaryText(results);
    m_games->setTaskRunning(false);
    m_games->setNewestLibraries(m_libraries->newestStored());
    updateUpgradeStatuses();
    updateStatus();
    m_games->refreshPanel(); // a game may have been left on Original (U4)
    runNextTask();
}

void MainWindow::updateUpgradeStatuses()
{
    m_gamesModel->setUpgradeStatuses(m_upgrader->statuses(m_gamesModel->games()));
}

void MainWindow::pickVersion(const QString &folder, const QString &selector, const VersionChoice &choice)
{
    const ScannedGame *game = m_gamesModel->game(m_gamesModel->indexOfFolder(folder));
    if (!game)
        return;
    const bool hold = taskRunning() && !m_choices->isRunning(); // the worker takes picks while it runs
    m_choices->pick(*game, selector, choice, hold);
    updateStatus();
}

void MainWindow::restoreAllOriginals()
{
    m_choices->restoreAll(m_gamesModel->games(), taskRunning() && !m_choices->isRunning());
    updateStatus();
}

int MainWindow::gamesToRestore() const
{
    return m_choices->gamesToRestore(m_gamesModel->games());
}

void MainWindow::runQueuedChoices()
{
    if (taskRunning() || !m_choices->hasQueued())
        return;
    // The queued picks act on the games as the last scan found them.
    m_choices->updateQueued(m_gamesModel->games());
    m_choices->runQueued();
}

void MainWindow::onGameUpdated(const ScannedGame &game)
{
    m_gamesModel->updateGame(game);
    updateUpgradeStatuses();
    LastScan saved;
    saved.time = m_lastScan;
    saved.games = m_gamesModel->games();
    saved.save(m_paths.data + u"/last-scan.json"_s);
    m_games->refreshPanel(game.game.folder);
}

bool MainWindow::taskRunning() const
{
    return m_scanner->isRunning() || m_libraries->isRunning() || m_choices->isRunning() || m_upgrader->isRunning();
}

void MainWindow::runScan()
{
    if (taskRunning())
        return;
    m_upgradeSummary.clear();
    DiscoveryOptions options;
    options.home = m_paths.home;
    options.compatibilityMode = m_settings->compatibilityMode();
    options.extraFolders = m_settings->extraFolders();
    m_scanner->start(options);
}

void MainWindow::onScanFinished(const LastScan &result)
{
    m_lastScan = result.time;
    m_settingsChanged = false;
    m_launchOptions = std::exchange(m_scanLaunchOptions, {});
    m_gamesModel->setGames(result.games, true);
    updateUpgradeStatuses();
    m_games->setScanned(true);
    m_games->setTaskRunning(false);
    qCInfo(lcApp).noquote() << u"Scan finished: %1 games, %2 with upscaler libraries"_s.arg(result.games.size())
                                   .arg(m_gamesModel->gamesWithLibraries());
    updateStatus();
    runNextTask();
}

void MainWindow::onDownloadFinished(const DownloadSummary &)
{
    m_downloadProgress.clear();
    m_games->setTaskRunning(false);
    m_games->setNewestLibraries(m_libraries->newestStored());
    updateUpgradeStatuses(); // newer libraries make upgrades available
    updateStatus();
    runNextTask();
}

void MainWindow::translatePortalPaths()
{
    const DocumentHostPaths lookup = portalHostPaths(); // asks the portal only for portal paths
    const auto toHost = [lookup](const QString &path) { return hostPath(path, lookup); };
    QStringList folders;
    for (const QString &folder : m_settings->extraFolders()) {
        const QString host = toHost(folder);
        if (!folders.contains(host))
            folders.append(host);
    }
    m_settings->setExtraFolders(folders);
    m_choices->translatePortalPaths(toHost);
}

void MainWindow::updateStatus()
{
    const bool running = taskRunning();
    const bool anyManual = m_settings->scanManual() || m_settings->downloadManual() || m_settings->upgradeManual();
    m_games->setUpdateAllEnabled(!running && anyManual,
                                 anyManual ? QString() : u"No tasks are included in Update All. Choose tasks in Settings, or run one from the arrow menu"_s);
    if (m_scanner->isRunning()) {
        m_games->setStatus(u"Scanning…"_s);
        return;
    }
    if (m_libraries->isRunning()) {
        m_games->setStatus(m_downloadProgress);
        return;
    }
    if (m_upgrader->isRunning()) {
        m_games->setStatus(m_upgradeProgress);
        return;
    }
    if (m_choices->isRunning()) {
        m_games->setStatus(m_choiceProgress);
        return;
    }
    if (!m_lastScan.isValid()) {
        m_games->setStatus({});
        return;
    }
    const QLocale locale;
    const QString when = m_lastScan.date() == QDate::currentDate()
                             ? locale.toString(m_lastScan.time(), QLocale::ShortFormat)
                             : locale.toString(m_lastScan, QLocale::ShortFormat);
    const qsizetype count = m_gamesModel->gamesWithLibraries();
    QString text = u"Last scanned %1, %2 %3 with libraries"_s.arg(when).arg(count).arg(count == 1 ? u"game"_s
                                                                                                   : u"games"_s);
    if (!m_upgradeSummary.isEmpty())
        text += u". "_s + m_upgradeSummary; // spec 07 U10
    if (m_settingsChanged)
        text += u". Settings changed: Update All to rescan"_s;
    m_games->setStatus(text);
}

void MainWindow::updateLogMark()
{
    // Opening the Log tab marks its warnings and errors read (spec 04 item 16).
    if (m_tabs->currentIndex() == LogTabIndex)
        m_settings->setLogReadUpTo(QDateTime::currentDateTime());
    const QDateTime readUpTo = m_settings->logReadUpTo();
    LogType worst = LogType::Info;
    for (const LogEntry &e : m_log->entries()) {
        if (readUpTo.isValid() && e.time <= readUpTo)
            continue;
        if (e.type == LogType::Error || e.type == LogType::Warning)
            worst = std::max(worst, e.type);
    }
    m_tabs->setTabIcon(LogTabIndex, worst == LogType::Error     ? QIcon::fromTheme(u"dialog-error"_s)
                                    : worst == LogType::Warning ? QIcon::fromTheme(u"dialog-warning"_s)
                                                                : QIcon());
    m_tabs->setTabToolTip(LogTabIndex, worst == LogType::Info ? QString() : u"New warnings or errors"_s);
}

void MainWindow::openGame(const QString &folder)
{
    m_tabs->setCurrentIndex(GamesTabIndex);
    m_games->openGame(folder);
}

void MainWindow::saveState()
{
    m_settings->setState(u"geometry"_s, saveGeometry());
    m_games->saveState();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveState();
    QMainWindow::closeEvent(event);
}

} // namespace ssu
