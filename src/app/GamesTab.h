#pragma once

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
    void setScanRunning(bool running);
    QAction *scanAction() const { return m_scanAction; }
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

Q_SIGNALS:
    void updateAllRequested();
    void runScanRequested();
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
    QString m_panelFolder; // the game shown in the panel, kept across rescans
    bool m_scanned = false;
    bool m_fitColumns = false;
};

} // namespace ssu
