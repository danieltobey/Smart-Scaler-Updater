#pragma once

#include "GameChoices.h"
#include "SelectorRows.h"
#include "Version.h"

#include <QHash>
#include <QStringList>
#include <QWidget>
#include <functional>

class QAction;
class QToolButton;
class QLabel;
class QLineEdit;
class QPushButton;
class QSplitter;
class QTreeView;

namespace ssu {

class AppSettings;
class GamePanel;
class GamesModel;
class GamesProxy;
struct ScannedGame;

// The Games tab (spec 04 W2, W3, W6): filter, table, game panel, status line and Update All.
class GamesTab : public QWidget {
    Q_OBJECT
public:
    GamesTab(GamesModel *model, AppSettings *settings, QWidget *parent = nullptr);

    void setStatus(const QString &text);
    void setUpdateAllEnabled(bool enabled, const QString &toolTip = {});
    // A task is running: the tasks can't be started again until it ends.
    void setTaskRunning(bool running);
    QAction *scanAction() const { return m_scanAction; }
    QAction *downloadAction() const { return m_downloadAction; }
    QAction *upgradeAction() const { return m_upgradeAction; }
    // The newest version of each library in the library store, for the game panel (spec 05 S7).
    void setNewestLibraries(const QHash<QString, Version> &newest);
    // Whether any scan result exists, for the placeholder line (W6).
    void setScanned(bool scanned);
    void saveState();
    // Selects a game and opens its panel, clearing the name filter if it hides the game.
    void openGame(const QString &folder);
    // The game panel's version selectors for a game (spec 06), shown with it.
    using SelectorProvider = std::function<QList<SelectorRow>(const ScannedGame &)>;
    void setSelectorProvider(SelectorProvider provider) { m_selectors = std::move(provider); }
    // The game's anti-cheats and whether Upgrade anyway is ticked (spec 07
    // U4), for the panel's line above the selectors.
    struct AntiCheatNotice {
        QStringList antiCheats;
        bool upgradeAnyway = false;
    };
    using AntiCheatProvider = std::function<AntiCheatNotice(const ScannedGame &)>;
    void setAntiCheatProvider(AntiCheatProvider provider) { m_antiCheats = std::move(provider); }
    // Shows the panel's game again if it is `folder` (any game when empty),
    // after its files or selectors changed.
    void refreshPanel(const QString &folder = {});
    QString panelFolder() const { return m_panelFolder; }

    QTreeView *view() const { return m_view; }
    GamesProxy *proxy() const { return m_proxy; }
    GamePanel *panel() const { return m_panel; }
    QPushButton *updateAllButton() const { return m_updateAll; }
    QLabel *statusLabel() const { return m_status; }
    QLabel *placeholder() const { return m_placeholder; }

Q_SIGNALS:
    void updateAllRequested();
    void runScanRequested();
    void downloadRequested();
    void upgradeRequested();
    void openSettingsRequested();
    // From the game panel's selectors (spec 06 V3-V5), for the game in `folder`.
    void versionPicked(const QString &folder, const QString &selector, const ssu::VersionChoice &choice);
    void noteEdited(const QString &folder, const QString &selector, const ssu::Version &version, const QString &note);
    void ratingChanged(const QString &folder, const QString &selector, const ssu::Version &version, ssu::Rating rating);
    // The panel's Upgrade anyway box (spec 07 U4), for the game in `folder`.
    void upgradeAnywayChanged(const QString &folder, bool on);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void restoreState();
    void showColumnMenu(const QPoint &pos);
    void updatePlaceholder();
    void onModelReset();
    void showPanelFor(const QModelIndex &proxyIndex);
    void closePanel();

    GamesModel *m_model;
    AppSettings *m_settings;
    GamesProxy *m_proxy;
    QLineEdit *m_filter;
    QTreeView *m_view;
    QSplitter *m_splitter;
    GamePanel *m_panel;
    QLabel *m_placeholder;
    QLabel *m_status;
    QPushButton *m_updateAll;
    QToolButton *m_taskMenu;
    QAction *m_scanAction;
    QAction *m_downloadAction;
    QAction *m_upgradeAction;
    QString m_panelFolder; // the game shown in the panel, kept across rescans
    bool m_scanned = false;
    bool m_fitColumns = false;
    SelectorProvider m_selectors;
    AntiCheatProvider m_antiCheats;
};

} // namespace ssu
