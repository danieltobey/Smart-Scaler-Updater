#pragma once

#include <QWidget>

class QListWidget;
class QPushButton;

namespace ssu {

class AppSettings;

// The Settings tab (spec 04 W10): one scrolling page of groups. Only settings
// that already have an effect are shown (W1); changes apply at once.
class SettingsTab : public QWidget {
    Q_OBJECT
public:
    SettingsTab(AppSettings *settings, QWidget *parent = nullptr);

    void setScanRunning(bool running);
    QPushButton *runScanButton() const { return m_runScan; }

Q_SIGNALS:
    void runScanRequested();

private:
    void addFolder();
    void removeFolder();
    void saveFolders();

    AppSettings *m_settings;
    QPushButton *m_runScan;
    QListWidget *m_folders;
    QPushButton *m_remove;
};

} // namespace ssu
