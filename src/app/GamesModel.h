#pragma once

#include "Scan.h"

#include <QAbstractItemModel>
#include <QHash>
#include <QSortFilterProxyModel>

namespace ssu {

// What Upgrade games would do or did with a game (spec 07 U10), for the
// Status column. Worked out when a scan, a task or a choice changes it, not
// when the table is drawn.
enum class UpgradeStatus {
    None,             // nothing to upgrade
    Available,        // "Upgrade available": a Latest upscaler would change
    SkippedAntiCheat, // "Skipped: anti-cheat": one would change, but the game has anti-cheat
    SkippedFilesPutBack, // "Skipped: launcher puts files back" (spec 06 V8a)
    Waiting,          // "Waiting until the game closes": the last run found it running
    WaitingForUpdate, // "Waiting until the update has finished": the launcher was installing or updating it
};

// The Games table (spec 04 W2): one row per game, whatever its library folders
// (spec 03 L5).
class GamesModel : public QAbstractItemModel {
    Q_OBJECT
public:
    enum Role {
        SortRole = Qt::UserRole, // versions as numbers, empty as an invalid value
        HasLibrariesRole,
        FolderRole,              // the game folder
    };

    explicit GamesModel(QObject *parent = nullptr);

    static int libraryColumn(int i) { return 2 + i; }
    static int statusColumn();
    static int columnTotal() { return statusColumn() + 1; }
    static constexpr int GameColumn = 0;
    static constexpr int LauncherColumn = 1;

    // `checked`: the install state is current (false for a saved scan, W4).
    void setGames(const QList<ScannedGame> &games, bool checked);
    const QList<ScannedGame> &games() const { return m_games; }
    // Replaces the game with the same folder after SSU changed its files
    // (spec 06); its install state check is unchanged.
    void updateGame(const ScannedGame &game);
    bool installStateChecked() const { return m_checked; }
    // The game of a row (top-level or child), or null.
    const ScannedGame *game(const QModelIndex &index) const;
    QModelIndex indexOfFolder(const QString &folder) const;
    qsizetype gamesWithLibraries() const;
    // Spec 07 U10, by game folder; games left out have none. Kept across setGames().
    void setUpgradeStatuses(const QHash<QString, UpgradeStatus> &statuses);
    UpgradeStatus upgradeStatus(const QString &folder) const { return m_upgrade.value(folder, UpgradeStatus::None); }

    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QList<ScannedGame> m_games;
    bool m_checked = false;
    QHash<QString, UpgradeStatus> m_upgrade;
};

// Sorting (versions numerically, empty last), the name filter, and only games
// with an upscaler library (spec 03 L9).
class GamesProxy : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit GamesProxy(QObject *parent = nullptr);

    void setNameFilter(const QString &text);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    QString m_name;
};

} // namespace ssu
