#include "GamesModel.h"

#include <KColorScheme>
#include <QCollator>
#include <QSet>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// A version as one number, for sorting; unknown versions sort below every known one.
qulonglong sortKey(const LibraryFile &f)
{
    if (!f.version)
        return 0;
    qulonglong key = 0;
    for (quint16 p : f.version->parts)
        key = (key << 16) | p;
    return key;
}

QString versionText(const LibraryFile &f, const std::optional<Version> &v)
{
    return v ? f.entry->shortVersion(*v) : u"unknown"_s;
}

// Files of a column.
QList<const LibraryFile *> columnFiles(const GameLibraries &libs, const QString &column)
{
    QList<const LibraryFile *> out;
    for (const LibraryFile &f : libs.files) {
        if (f.entry->column == column)
            out.append(&f);
    }
    return out;
}

// "binaries/: 310.9.1" per folder holding the column, when the folders hold
// different versions of it (spec 03 L5); empty when they agree.
QStringList folderVersions(const GameLibraries &libs, const QString &column)
{
    QStringList lines;
    QSet<QString> versions;
    for (const QString &folder : libs.folders()) {
        const LibraryFile *f = libs.columnFile(column, &folder);
        if (!f)
            continue;
        const QString text = f->version ? f->shortVersion() : u"unknown"_s;
        versions.insert(text);
        lines << (folder.isEmpty() ? u"(game folder)"_s : folder + u'/') + u": "_s + text;
    }
    return versions.size() > 1 ? lines : QStringList();
}

// Frame generation that shares a column's selector but has no column of its
// own (FSR SDK 2.x, spec 06 V1): the highest version, for the cell's tooltip.
const LibraryFile *pairedFrameGeneration(const GameLibraries &libs, const QString &column)
{
    const LibraryFile *best = nullptr;
    for (const LibraryFile &f : libs.files) {
        if (f.entry->selector != column || !f.entry->column.isEmpty() || f.entry->feature != u"frame generation"_s
)
            continue;
        if (!best || (f.version && (!best->version || *f.version > *best->version)))
            best = &f;
    }
    return best;
}

// The Status column, most pressing first: what the launcher is doing now,
// what a game update did, then Upgrade games (spec 07 U10), then the
// folders' versions.
QString statusText(const ScannedGame &s, bool checked, UpgradeStatus upgrade)
{
    if (checked && s.game.installState != InstallState::Installed)
        return installStateName(s.game.installState);
    if (std::ranges::any_of(s.libraries.files, [](const LibraryFile &f) { return f.wentDownFrom.has_value(); }))
        return u"Version went down"_s;
    if (s.libraries.changedByGameUpdate)
        return u"Changed by game update"_s;
    switch (upgrade) {
    case UpgradeStatus::Waiting:
        return u"Waiting until the game closes"_s;
    case UpgradeStatus::WaitingForUpdate:
        return u"Waiting until the update has finished"_s;
    case UpgradeStatus::SkippedAntiCheat:
        return u"Skipped: anti-cheat"_s;
    case UpgradeStatus::SkippedFilesPutBack:
        return u"Skipped: launcher puts files back"_s;
    case UpgradeStatus::Available:
        return u"Upgrade available"_s;
    case UpgradeStatus::None:
        break;
    }
    if (std::ranges::any_of(Catalogue::columns(),
                            [&](const QString &c) { return !folderVersions(s.libraries, c).isEmpty(); }))
        return u"Versions differ between folders"_s;
    return {};
}

} // namespace

GamesModel::GamesModel(QObject *parent) : QAbstractItemModel(parent) {}

int GamesModel::statusColumn()
{
    return libraryColumn(int(Catalogue::columns().size()));
}

void GamesModel::setGames(const QList<ScannedGame> &games, bool checked)
{
    beginResetModel();
    m_games = games;
    m_checked = checked;
    endResetModel();
}

void GamesModel::updateGame(const ScannedGame &game)
{
    const QModelIndex at = indexOfFolder(game.game.folder);
    if (!at.isValid())
        return;
    m_games[at.row()] = game;
    Q_EMIT dataChanged(at, index(at.row(), columnTotal() - 1));
}

void GamesModel::setUpgradeStatuses(const QHash<QString, UpgradeStatus> &statuses)
{
    QHash<QString, UpgradeStatus> kept;
    for (auto it = statuses.cbegin(); it != statuses.cend(); ++it) {
        if (it.value() != UpgradeStatus::None)
            kept.insert(it.key(), it.value());
    }
    if (kept == m_upgrade)
        return;
    m_upgrade = std::move(kept);
    if (!m_games.isEmpty())
        Q_EMIT dataChanged(index(0, statusColumn()), index(int(m_games.size()) - 1, statusColumn()));
}

const ScannedGame *GamesModel::game(const QModelIndex &index) const
{
    if (!index.isValid() || index.model() != this)
        return nullptr;
    return index.row() < m_games.size() ? &m_games.at(index.row()) : nullptr;
}

QModelIndex GamesModel::indexOfFolder(const QString &folder) const
{
    for (qsizetype i = 0; i < m_games.size(); ++i) {
        if (m_games.at(i).game.folder == folder)
            return index(int(i), 0);
    }
    return {};
}

qsizetype GamesModel::gamesWithLibraries() const
{
    return std::ranges::count_if(m_games, [](const ScannedGame &s) { return !s.libraries.isEmpty(); });
}

QModelIndex GamesModel::index(int row, int column, const QModelIndex &parent) const
{
    if (parent.isValid() || column < 0 || column >= columnTotal() || row < 0 || row >= m_games.size())
        return {};
    return createIndex(row, column);
}

QModelIndex GamesModel::parent(const QModelIndex &) const
{
    return {}; // one row per game (spec 03 L5)
}

int GamesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_games.size());
}

int GamesModel::columnCount(const QModelIndex &) const
{
    return columnTotal();
}

QVariant GamesModel::data(const QModelIndex &index, int role) const
{
    const ScannedGame *s = game(index);
    if (!s)
        return {};
    const int col = index.column();

    if (role == FolderRole)
        return s->game.folder;
    if (role == HasLibrariesRole)
        return !s->libraries.isEmpty();

    if (col == GameColumn) {
        if (role == Qt::DisplayRole || role == SortRole)
            return s->game.name;
        return {};
    }
    if (col == LauncherColumn) {
        if (role == Qt::DisplayRole || role == SortRole)
            return s->game.launcherLabel();
        if (role == Qt::ToolTipRole && !s->game.alsoIn.isEmpty())
            return s->game.launchersText();
        return {};
    }
    if (col == statusColumn()) {
        if (role == Qt::DisplayRole || role == SortRole)
            return statusText(*s, m_checked, upgradeStatus(s->game.folder));
        return {};
    }

    // A library column (spec 03 L9): the highest version of the game's files (L5).
    const QString column = Catalogue::columns().at(col - libraryColumn(0));
    const LibraryFile *shown = s->libraries.columnFile(column, nullptr);
    if (!shown)
        return {};
    const QList<const LibraryFile *> files = columnFiles(s->libraries, column);
    const auto down = std::ranges::find_if(files, [](const LibraryFile *f) { return f->wentDownFrom.has_value(); });
    switch (role) {
    case Qt::DisplayRole:
        return shown->shortVersion();
    case SortRole:
        return sortKey(*shown);
    case Qt::ForegroundRole:
        if (down != files.end())
            return KColorScheme(QPalette::Active, KColorScheme::View).foreground(KColorScheme::NeutralText);
        return {};
    case Qt::ToolTipRole: {
        QStringList lines = folderVersions(s->libraries, column);
        if (down != files.end())
            lines << u"Went down from %1, probably a game update"_s.arg(versionText(**down, (*down)->wentDownFrom));
        if (shown->original && shown->original != shown->version)
            lines << u"Original: %1, from %2"_s.arg(versionText(*shown, shown->original),
                                                    shown->originalSource == u"DLSS Updater backup"_s
                                                        ? u"DLSS Updater's backup"_s
                                                        : shown->originalSource);
        if (!shown->version && !shown->versionError.isEmpty())
            lines << u"Version unknown: "_s + shown->versionError;
        if (const LibraryFile *fg = pairedFrameGeneration(s->libraries, column))
            lines << u"Frame generation: "_s + versionText(*fg, fg->version);
        return lines.isEmpty() ? QVariant() : QVariant(lines.join(u'\n'));
    }
    }
    return {};
}

QVariant GamesModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    if (section == GameColumn)
        return u"Game"_s;
    if (section == LauncherColumn)
        return u"Launcher"_s;
    if (section == statusColumn())
        return u"Status"_s;
    if (section >= libraryColumn(0) && section < statusColumn())
        return Catalogue::columns().at(section - libraryColumn(0));
    return {};
}

GamesProxy::GamesProxy(QObject *parent) : QSortFilterProxyModel(parent)
{
    setSortRole(GamesModel::SortRole);
    setDynamicSortFilter(true);
}

void GamesProxy::setNameFilter(const QString &text)
{
    if (text == m_name)
        return;
    beginFilterChange();
    m_name = text;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

bool GamesProxy::filterAcceptsRow(int sourceRow, const QModelIndex &) const
{
    const QModelIndex index = sourceModel()->index(sourceRow, GamesModel::GameColumn);
    if (!index.data(GamesModel::HasLibrariesRole).toBool())
        return false;
    return m_name.isEmpty() || index.data(Qt::DisplayRole).toString().contains(m_name, Qt::CaseInsensitive);
}

bool GamesProxy::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const QVariant l = left.data(GamesModel::SortRole);
    const QVariant r = right.data(GamesModel::SortRole);
    const bool lEmpty = !l.isValid() || (l.typeId() == QMetaType::QString && l.toString().isEmpty());
    const bool rEmpty = !r.isValid() || (r.typeId() == QMetaType::QString && r.toString().isEmpty());
    if (lEmpty != rEmpty)
        return sortOrder() == Qt::AscendingOrder ? rEmpty : lEmpty; // empty last either way
    if (!lEmpty && l.typeId() == QMetaType::ULongLong)
        return l.toULongLong() < r.toULongLong();
    if (!lEmpty) {
        static const QCollator collator = [] {
            QCollator c;
            c.setCaseSensitivity(Qt::CaseInsensitive);
            c.setNumericMode(true);
            return c;
        }();
        const int c = collator.compare(l.toString(), r.toString());
        if (c != 0)
            return c < 0;
    }
    // Ties (and two empty cells): by game name, always A to Z.
    const QString ln = left.siblingAtColumn(GamesModel::GameColumn).data(GamesModel::SortRole).toString();
    const QString rn = right.siblingAtColumn(GamesModel::GameColumn).data(GamesModel::SortRole).toString();
    const bool less = QString::compare(ln, rn, Qt::CaseInsensitive) < 0;
    return sortOrder() == Qt::AscendingOrder ? less : !less && ln.compare(rn, Qt::CaseInsensitive) != 0;
}

} // namespace ssu
