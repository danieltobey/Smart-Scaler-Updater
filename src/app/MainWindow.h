#pragma once

#include <QDateTime>
#include <QMainWindow>

class QTabWidget;

namespace ssu {

class AppSettings;
class GamesModel;
class GamesTab;
class LogModel;
class LogTab;
class ScanController;
class SettingsTab;
struct LastScan;

// Where the window reads and writes; tests point these at temporary folders.
struct AppPaths {
    QString home;     // the user's home, read by discovery
    QString settings; // settings INI file
    QString data;     // folder for the library records and the last scan
};

// SSU's one window (spec 04): Games, Log and Settings tabs.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(const AppPaths &paths, LogModel *log, QWidget *parent = nullptr);
    ~MainWindow() override;

    enum Tab { GamesTabIndex, LogTabIndex, SettingsTabIndex };

    QTabWidget *tabs() const { return m_tabs; }
    GamesTab *gamesTab() const { return m_games; }
    LogTab *logTab() const { return m_logTab; }
    SettingsTab *settingsTab() const { return m_settingsTab; }
    GamesModel *gamesModel() const { return m_gamesModel; }
    ScanController *scanner() const { return m_scanner; }
    AppSettings *settings() const { return m_settings; }

    // Update All (W5): runs every included task (phase 1: the scan).
    void updateAll();
    // Individual Scan for games action: runs whatever its boxes say.
    void runScan();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void onScanFinished(const LastScan &result);
    void updateStatus();
    void updateLogMark();
    void openGame(const QString &folder);
    void saveState();

    AppPaths m_paths;
    LogModel *m_log;
    AppSettings *m_settings;
    GamesModel *m_gamesModel;
    ScanController *m_scanner;
    QTabWidget *m_tabs;
    GamesTab *m_games;
    LogTab *m_logTab;
    SettingsTab *m_settingsTab;
    QDateTime m_lastScan;
    bool m_settingsChanged = false;
};

} // namespace ssu
