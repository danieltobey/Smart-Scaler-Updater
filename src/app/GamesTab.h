#pragma once

#include "Version.h"

#include <QHash>
#include <QWidget>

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
    // The newest version of each library in the library store, for the game panel (spec 05 S7).
    void setNewestLibraries(const QHash<QString, Version> &newest);
    // Whether any scan result exists, for the placeholder line (W6).
    void setScanned(bool scanned);
    void saveState();
    // Selects a game and opens its panel, clearing the name filter if it hides the game.
    void openGame(const QString &folder);

    QTreeView *view() const { return m_view; }
    GamesProxy *proxy() const { return m_proxy; }
    GamePanel *panel() const { return m_panel; }
    QPushButton *updateAllButton() const { return m_updateAll; }
    QLabel *placeholder() const { return m_placeholder; }
    QToolButton *expandButton() const { return m_expand; }

Q_SIGNALS:
    void updateAllRequested();
    void runScanRequested();
    void downloadRequested();
    void openSettingsRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void restoreState();
    void showColumnMenu(const QPoint &pos);
    void updatePlaceholder();
    void onModelReset();
    void showPanelFor(const QModelIndex &proxyIndex);
    void closePanel();
    // Shows every game's folder lines, or only the games' own rows (remembered, W7).
    void setExpanded(bool expanded);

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
    QToolButton *m_expand;
    bool m_expanded = true;
    QAction *m_scanAction;
    QAction *m_downloadAction;
    QString m_panelFolder; // the game shown in the panel, kept across rescans
    bool m_scanned = false;
    bool m_fitColumns = false;
};

} // namespace ssu
