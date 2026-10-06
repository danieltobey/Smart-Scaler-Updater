#include "GamesModel.h"

#include <KColorScheme>
#include <QCollator>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

constexpr quintptr TopLevel = 0; // internal ID of a game row; a child's is its game's row + 1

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

// Files of a column in a folder line, or in the whole game when `folder` is null.
QList<const LibraryFile *> columnFiles(const GameLibraries &libs, const QString &column, const QString *folder)
{
    QList<const LibraryFile *> out;
    for (const LibraryFile &f : libs.files) {
        if (f.entry->column == column && (!folder || f.folder() == *folder))
            out.append(&f);
    }
    return out;
}

// Frame generation that shares a column's selector but has no column of its
// own (FSR SDK 2.x, spec 06 V1): the highest version, for the cell's tooltip.
const LibraryFile *pairedFrameGeneration(const GameLibraries &libs, const QString &column, const QString *folder)
{
    const LibraryFile *best = nullptr;
    for (const LibraryFile &f : libs.files) {
        if (f.entry->selector != column || !f.entry->column.isEmpty() || f.entry->feature != u"frame generation"_s
            || (folder && f.folder() != *folder))
            continue;
        if (!best || (f.version && (!best->version || *f.version > *best->version)))
            best = &f;
    }
    return best;
}

QString statusText(const ScannedGame &s, bool checked)
{
    if (checked && s.game.installState != InstallState::Installed)
        return installStateName(s.game.installState);
    if (std::ranges::any_of(s.libraries.files, [](const LibraryFile &f) { return f.wentDownFrom.has_value(); }))
        return u"Version went down"_s;
    if (s.libraries.changedByGameUpdate)
        return u"Changed by game update"_s;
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
    m_children.clear();
    for (const ScannedGame &s : std::as_const(m_games)) {
        const QStringList folders = s.libraries.folders();
        m_children.append(folders.size() > 1 ? folders : QStringList());
    }
    endResetModel();
}

void GamesModel::updateGame(const ScannedGame &game)
{
    const QModelIndex at = indexOfFolder(game.game.folder);
    if (!at.isValid())
        return;
    const QStringList folders = game.libraries.folders();
    const QStringList children = folders.size() > 1 ? folders : QStringList();
    if (children != m_children.at(at.row())) {
        // Folder lines appear or go: rebuild.
        QList<ScannedGame> games = m_games;
        games[at.row()] = game;
        setGames(games, m_checked);
        return;
    }
    m_games[at.row()] = game;
    const int last = columnTotal() - 1;
    Q_EMIT dataChanged(at, index(at.row(), last));
    if (!children.isEmpty())
        Q_EMIT dataChanged(index(0, 0, at), index(int(children.size()) - 1, last, at));
}

const ScannedGame *GamesModel::game(const QModelIndex &index) const
{
    if (!index.isValid() || index.model() != this)
        return nullptr;
    const qsizetype row = index.internalId() == TopLevel ? index.row() : qsizetype(index.internalId() - 1);
    return row < m_games.size() ? &m_games.at(row) : nullptr;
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

QStringList GamesModel::childFolders(int gameRow) const
{
    return m_children.value(gameRow);
}

QModelIndex GamesModel::index(int row, int column, const QModelIndex &parent) const
{
    if (column < 0 || column >= columnTotal() || row < 0)
        return {};
    if (!parent.isValid())
        return row < m_games.size() ? createIndex(row, column, TopLevel) : QModelIndex();
    if (parent.internalId() != TopLevel || row >= childFolders(parent.row()).size())
        return {};
    return createIndex(row, column, quintptr(parent.row()) + 1);
}

QModelIndex GamesModel::parent(const QModelIndex &child) const
{
    if (!child.isValid() || child.internalId() == TopLevel)
        return {};
    return createIndex(int(child.internalId() - 1), 0, TopLevel);
}

int GamesModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid())
        return int(m_games.size());
    if (parent.internalId() != TopLevel || parent.column() != 0)
        return 0;
    return int(childFolders(parent.row()).size());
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
    const bool isChild = index.internalId() != TopLevel;
    const QString folder = isChild ? childFolders(int(index.internalId() - 1)).at(index.row()) : QString();
    const int col = index.column();

    if (role == FolderRole)
        return s->game.folder;
    if (role == HasLibrariesRole)
        return !s->libraries.isEmpty();

    if (col == GameColumn) {
        if (role == Qt::DisplayRole)
            return isChild ? (folder.isEmpty() ? u"(game folder)"_s : folder) : s->game.name;
        if (role == SortRole)
            return isChild ? folder : s->game.name;
        if (role == Qt::ToolTipRole && isChild)
            return s->game.folder + u'/' + folder;
        return {};
    }
    if (col == LauncherColumn) {
        if (isChild)
            return {};
        if (role == Qt::DisplayRole || role == SortRole)
            return s->game.launcherLabel();
        if (role == Qt::ToolTipRole && !s->game.alsoIn.isEmpty())
            return s->game.launchersText();
        return {};
    }
    if (col == statusColumn()) {
        if (isChild)
            return {};
        if (role == Qt::DisplayRole || role == SortRole)
            return statusText(*s, m_checked);
        return {};
    }

    // A library column (spec 03 L9): the highest version of the line's files.
    const QString column = Catalogue::columns().at(col - libraryColumn(0));
    const QString *scope = isChild ? &folder : nullptr;
    const LibraryFile *shown = s->libraries.columnFile(column, scope);
    if (!shown)
        return {};
    const QList<const LibraryFile *> files = columnFiles(s->libraries, column, scope);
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
        QStringList lines;
        if (down != files.end())
            lines << u"Went down from %1, probably a game update"_s.arg(versionText(**down, (*down)->wentDownFrom));
        if (shown->original && shown->original != shown->version)
            lines << u"Original: %1, from %2"_s.arg(versionText(*shown, shown->original),
                                                    shown->originalSource == u"DLSS Updater backup"_s
                                                        ? u"DLSS Updater's backup"_s
                                                        : shown->originalSource);
        if (!shown->version && !shown->versionError.isEmpty())
            lines << u"Version unknown: "_s + shown->versionError;
        if (const LibraryFile *fg = pairedFrameGeneration(s->libraries, column, scope))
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

bool GamesProxy::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (sourceParent.isValid())
        return true; // a folder line shows with its game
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
