#pragma once

#include "GameChoices.h"
#include "LibraryController.h"
#include "LibrarySources.h"

#include <QDateTime>
#include <QMainWindow>

class QTabWidget;

namespace ssu {

class AppSettings;
class ChoiceController;
class GamesModel;
class GamesTab;
class LibraryController;
class LogModel;
class LogTab;
class ScanController;
class SettingsTab;
class UpgradeController;
struct DownloadSummary;
struct GameUpgradeResult;
struct LastScan;
struct ScannedGame;

// Where the window reads and writes; tests point these at temporary folders.
struct AppPaths {
    QString home;     // the user's home, read by discovery
    QString settings; // settings INI file
    QString data;     // folder for the library records, the last scan and the library store
    QString sys = QStringLiteral("/sys"); // where the graphics cards are read (spec 07 U5)
};

// SSU's one window (spec 04): Games, Log and Settings tabs.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    // `http` defaults to the network; tests pass recorded responses.
    MainWindow(const AppPaths &paths, LogModel *log, LibraryDownloader::HttpFactory http = {},
               QWidget *parent = nullptr);
    ~MainWindow() override;

    enum Tab { GamesTabIndex, LogTabIndex, SettingsTabIndex };

    QTabWidget *tabs() const { return m_tabs; }
    GamesTab *gamesTab() const { return m_games; }
    LogTab *logTab() const { return m_logTab; }
    SettingsTab *settingsTab() const { return m_settingsTab; }
    GamesModel *gamesModel() const { return m_gamesModel; }
    ScanController *scanner() const { return m_scanner; }
    LibraryController *libraries() const { return m_libraries; }
    AppSettings *settings() const { return m_settings; }
    ChoiceController *choices() const { return m_choices; }
    UpgradeController *upgrader() const { return m_upgrader; }

    // Update All (W5): runs every included task, one at a time: the scan,
    // then Download newer libraries, which needs the scan's result (spec 05
    // S6), then Upgrade games, which uses what was just fetched (spec 07 U1).
    void updateAll();
    // Individual Scan for games action: runs whatever its boxes say.
    void runScan();
    // Individual Download newer libraries action, for the games last scanned.
    void runDownload();
    // Individual Upgrade games action, for the games last scanned (spec 07 U1).
    void runUpgrade();
    // Steam's launch options read by the last scan (spec 07 U3a), by app ID.
    const QHash<QString, QString> &launchOptions() const { return m_launchOptions; }
    // A pick in the game panel (spec 06 V3): applied at once, or after the
    // running task.
    void pickVersion(const QString &folder, const QString &selector, const VersionChoice &choice);
    // Settings' Restore all games to original upscaler versions, confirmed (V11).
    void restoreAllOriginals();
    // Games Restore all would change, for its confirmation.
    int gamesToRestore() const;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void onScanFinished(const LastScan &result);
    void onDownloadFinished(const DownloadSummary &summary);
    void onUpgradeFinished(const QList<GameUpgradeResult> &results);
    void onGameUpdated(const ScannedGame &game);
    // After a task: the next one Update All included, else the held picks.
    void runNextTask();
    // Spec 07 U10: the Status column's Upgrade games part, worked out again.
    void updateUpgradeStatuses();
    // After a task ends: queued picks run (spec 06).
    void runQueuedChoices();
    bool taskRunning() const;
    void updateStatus();
    // Spec 04 W10: real paths for what earlier builds saved as document-portal paths.
    void translatePortalPaths();
    void updateLogMark();
    void openGame(const QString &folder);
    void saveState();

    AppPaths m_paths;
    LogModel *m_log;
    AppSettings *m_settings;
    GamesModel *m_gamesModel;
    ScanController *m_scanner;
    LibraryController *m_libraries;
    ChoiceController *m_choices;
    UpgradeController *m_upgrader;
    QTabWidget *m_tabs;
    GamesTab *m_games;
    LogTab *m_logTab;
    SettingsTab *m_settingsTab;
    QDateTime m_lastScan;
    bool m_settingsChanged = false;
    // Update All's tasks still to run after the current one.
    bool m_downloadNext = false;
    bool m_upgradeNext = false;
    QHash<QString, QString> m_launchOptions;     // spec 07 U3a, from the last scan; never saved
    QHash<QString, QString> m_scanLaunchOptions; // written by the scan's thread, taken when it ends
    QString m_upgradeProgress;  // status line text while upgrading
    QString m_upgradeSummary;   // the last run's result, until another task starts
    QString m_downloadProgress; // status line text while downloading
    ProgressThrottle m_downloadThrottle;
    QString m_choiceProgress;   // status line text while applying a pick
};

} // namespace ssu
