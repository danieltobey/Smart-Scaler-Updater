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

private:
    void addFolder();
    void removeFolder();
    void saveFolders();

    AppSettings *m_settings;
    QListWidget *m_folders;
    QPushButton *m_remove;
};

} // namespace ssu
