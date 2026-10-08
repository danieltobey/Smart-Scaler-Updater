#pragma once

#include <QWidget>

#include <functional>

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

    // How many games Restore all would change (spec 06 V11): games with an
    // upscaler file SSU changed. Asked when the button is pressed; none set counts as 0.
    void setRestoreCounter(std::function<int()> counter) { m_restoreCounter = std::move(counter); }
    QPushButton *restoreButton() const { return m_restore; }

Q_SIGNALS:
    // The user confirmed Restore all games to original upscaler versions.
    void restoreAllRequested();

private:
    void addFolder();
    void removeFolder();
    void saveFolders();
    void confirmRestoreAll();

    AppSettings *m_settings;
    QListWidget *m_folders;
    QPushButton *m_remove;
    QPushButton *m_restore;
    std::function<int()> m_restoreCounter;
};

} // namespace ssu
