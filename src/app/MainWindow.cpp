#include "MainWindow.h"
#include "AppSettings.h"
#include "GamesModel.h"
#include "GamesTab.h"
#include "Log.h"
#include "LogModel.h"
#include "LogTab.h"
#include "ScanController.h"
#include "SettingsTab.h"

#include <QCloseEvent>
#include <QLocale>
#include <QPushButton>
#include <QTabWidget>

using namespace Qt::StringLiterals;

namespace ssu {

MainWindow::MainWindow(const AppPaths &paths, LogModel *log, QWidget *parent)
    : QMainWindow(parent), m_paths(paths), m_log(log)
{
    setWindowTitle(u"Smart Scaler Updater"_s);
    m_settings = new AppSettings(m_paths.settings, this);
    m_gamesModel = new GamesModel(this);
    const Catalogue &catalogue = Catalogue::builtIn();
    m_scanner = new ScanController(catalogue, m_paths.data + u"/libraries.json"_s, m_paths.data + u"/last-scan.json"_s,
                                   this);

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

    connect(m_games, &GamesTab::updateAllRequested, this, &MainWindow::updateAll);
    connect(m_games, &GamesTab::openSettingsRequested, this, [this] { m_tabs->setCurrentIndex(SettingsTabIndex); });
    connect(m_games, &GamesTab::runScanRequested, this, &MainWindow::runScan);
    connect(m_logTab, &LogTab::openGameRequested, this, &MainWindow::openGame);
    connect(m_scanner, &ScanController::started, this, [this] {
        m_games->setScanRunning(true);
        updateStatus();
    });
    connect(m_scanner, &ScanController::finished, this, &MainWindow::onScanFinished);
    connect(m_settings, &AppSettings::discoveryChanged, this, [this] {
        m_settingsChanged = m_lastScan.isValid();
        updateStatus();
    });
    connect(m_settings, &AppSettings::scanManualChanged, this, &MainWindow::updateStatus);
    connect(m_log, &LogModel::entryAdded, this, &MainWindow::updateLogMark);
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::updateLogMark);

    // First launch opens on Settings, every later one on Games (spec 01 item 23, W7).
    m_tabs->setCurrentIndex(m_settings->firstLaunch() ? SettingsTabIndex : GamesTabIndex);
    m_settings->setLaunched();
    if (!restoreGeometry(m_settings->state(u"geometry"_s)))
        resize(1100, 650);
    updateStatus();
    updateLogMark();
}

MainWindow::~MainWindow() = default;

void MainWindow::updateAll()
{
    if (m_settings->scanManual())
        runScan();
}

void MainWindow::runScan()
{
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
    m_gamesModel->setGames(result.games, true);
    m_games->setScanned(true);
    m_games->setScanRunning(false);
    qCInfo(lcApp).noquote() << u"Scan finished: %1 games, %2 with upscaler libraries"_s.arg(result.games.size())
                                   .arg(m_gamesModel->gamesWithLibraries());
    updateStatus();
}

void MainWindow::updateStatus()
{
    const bool running = m_scanner->isRunning();
    const bool anyManual = m_settings->scanManual();
    m_games->setUpdateAllEnabled(!running && anyManual,
                                 anyManual ? QString() : u"No tasks are included in Update All. Choose tasks in Settings, or run one from the arrow menu"_s);
    if (running) {
        m_games->setStatus(u"Scanning…"_s);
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
