#pragma once

#include "Scan.h"

#include <QAbstractItemModel>
#include <QSortFilterProxyModel>

namespace ssu {

// The Games table (spec 04 W2): one top-level row per game, and one child row
// per library folder for a game with libraries in several folders (spec 03 L5).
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

    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    QStringList childFolders(int gameRow) const;

    QList<ScannedGame> m_games;
    QList<QStringList> m_children; // per game: folder lines, empty if only one
    bool m_checked = false;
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
