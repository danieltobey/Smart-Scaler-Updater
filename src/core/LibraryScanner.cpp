#include "LibraryScanner.h"
#include "Log.h"
#include "PeVersion.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QSet>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

constexpr auto BackupSuffix = u".dlsss"; // DLSS Updater's backup of the original
const QString DlssUpdaterBackup = u"DLSS Updater backup"_s;
const QString FirstSeen = u"first seen"_s;

QDirIterator walk(const QString &folder)
{
    // Lists names only and never enters linked folders (L2).
    return QDirIterator(folder, QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
}

bool isInside(const QString &path, const QString &folder)
{
    return path.startsWith(folder + u'/');
}

} // namespace

QString LibraryFile::folder() const
{
    const qsizetype slash = relativePath.lastIndexOf(u'/');
    return slash < 0 ? QString() : relativePath.first(slash);
}

QString LibraryFile::shortVersion() const
{
    return version ? entry->shortVersion(*version) : u"unknown"_s;
}

QStringList GameLibraries::folders() const
{
    QStringList out;
    for (const LibraryFile &f : files) {
        if (!out.contains(f.folder()))
            out << f.folder();
    }
    return out;
}

const LibraryFile *GameLibraries::columnFile(const QString &column, const QString *folder) const
{
    const LibraryFile *best = nullptr;
    for (const LibraryFile &f : files) {
        if ((folder && f.folder() != *folder) || f.entry->column != column)
            continue;
        if (!best || (f.version && (!best->version || *f.version > *best->version)))
            best = &f;
    }
    return best;
}

QString GameLibraries::columnText(const QString &folder, const QString &column) const
{
    const LibraryFile *f = columnFile(column, &folder);
    return f ? f->shortVersion() : QString();
}

QString GameLibraries::columnOriginal(const QString &folder, const QString &column) const
{
    const LibraryFile *f = columnFile(column, &folder);
    if (!f || !f->original || f->original == f->version)
        return {};
    return u"Original: %1 (%2)"_s.arg(f->entry->shortVersion(*f->original), f->originalSource);
}

LibraryScanner::LibraryScanner(const Catalogue &catalogue, const LibraryRecords *store)
    : m_catalogue(catalogue), m_store(store)
{
}

bool LibraryScanner::containsLibrary(const QString &folder, const Catalogue &catalogue)
{
    const QString root = QFileInfo(folder).canonicalFilePath();
    if (root.isEmpty())
        return false;
    for (QDirIterator it = walk(root); it.hasNext();) {
        const QFileInfo info = it.nextFileInfo();
        if (!info.fileName().endsWith(u".dll", Qt::CaseInsensitive) || !catalogue.match(info.fileName()))
            continue;
        if (info.isSymLink() && !isInside(info.canonicalFilePath(), root))
            continue;
        return true;
    }
    return false;
}

GameLibraries LibraryScanner::scan(const QString &gameFolder) const
{
    GameLibraries result;
    const QString root = QFileInfo(gameFolder).canonicalFilePath();
    if (root.isEmpty())
        return result;
    result.root = root;

    QHash<QString, QString> backups; // live library path (lower case) -> backup path
    QStringList backupPaths;
    for (QDirIterator it = walk(root); it.hasNext();) {
        const QFileInfo info = it.nextFileInfo();
        const QString name = info.fileName();
        const bool isDll = name.endsWith(u".dll", Qt::CaseInsensitive);
        const bool isBackup = name.endsWith(BackupSuffix, Qt::CaseInsensitive);
        if (!isDll && !isBackup)
            continue;
        const QString base = isBackup ? name.chopped(QStringView(BackupSuffix).size()) + u".dll"_s : name;
        const CatalogueEntry *entry = m_catalogue.match(base);
        if (!entry)
            continue;
        if (info.isSymLink() && !isInside(info.canonicalFilePath(), root)) {
            qCInfo(lcLibraries).noquote() << "Skipping link leading outside the game folder:" << info.filePath();
            continue;
        }
        if (isBackup) {
            const QString live = info.path() + u'/' + base;
            backups.insert(live.toLower(), info.filePath());
            backupPaths << info.filePath();
            continue;
        }
        LibraryFile f;
        f.entry = entry;
        f.relativePath = info.filePath().sliced(root.size() + 1);
        f.size = info.size();
        f.modified = info.lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
        result.files.append(std::move(f));
    }
    std::ranges::sort(result.files, {}, &LibraryFile::relativePath);

    QSet<QString> pairedBackups;
    for (LibraryFile &f : result.files) {
        const QString path = root + u'/' + f.relativePath;
        const LibraryRecord *previous = m_store ? m_store->find(path) : nullptr;
        const bool unchanged = previous && previous->size == f.size && previous->modified == f.modified;
        // Only NVIDIA makes development builds that show a watermark (spec 07 U7).
        const bool nvidia = f.entry->brand == "DLSS"_L1;
        if (unchanged) {
            f.version = previous->version;
            f.developmentBuild = previous->developmentBuild;
            if (nvidia && previous->developmentBuildUnread)
                f.developmentBuild = isDevelopmentBuildFile(path);
        } else {
            const PeVersionResult read = readPeVersionFile(path, nvidia ? &f.developmentBuild : nullptr);
            f.version = read.version;
            if (!f.version) {
                f.versionError = read.error;
                qCWarning(lcLibraries).noquote() << "Unknown version:" << path << ":" << read.error;
            }
        }
        if (previous && !unchanged) {
            const bool wentDown = f.version && previous->version && *f.version < *previous->version;
            if (wentDown || previous->installedBySsu)
                result.changedByGameUpdate = true;
            if (wentDown) {
                f.wentDownFrom = previous->version;
                const LogScope important(LogScope::Important);
                qCWarning(lcLibraries).noquote() << "Version went down, probably a game update:" << f.relativePath
                                                 << f.entry->shortVersion(*previous->version) << "->"
                                                 << f.shortVersion();
            }
        }

        // The original version: another tool's backup, else what SSU first saw (L6, L7).
        const QString backup = backups.value(path.toLower());
        if (!backup.isEmpty()) {
            pairedBackups.insert(backup);
            const PeVersionResult read = readPeVersionFile(backup);
            if (read.version) {
                f.original = read.version;
                f.originalSource = DlssUpdaterBackup;
            } else {
                qCWarning(lcLibraries).noquote() << "Unknown version of backup:" << backup << ":" << read.error;
            }
        }
        if (!f.original && previous && previous->original) {
            f.original = previous->original;
            f.originalSource = previous->originalSource;
        }
        if (!f.original && f.version) {
            f.original = f.version;
            f.originalSource = FirstSeen;
        }

        LibraryRecord r;
        r.size = f.size;
        r.modified = f.modified;
        r.version = f.version;
        r.original = f.original;
        r.originalSource = f.originalSource;
        r.developmentBuild = f.developmentBuild;
        r.installedBySsu = previous && unchanged && previous->installedBySsu;
        result.records.insert(path, r);
    }
    for (const QString &b : std::as_const(backupPaths)) {
        if (!pairedBackups.contains(b))
            qCInfo(lcLibraries).noquote() << "Backup with no library beside it, ignored:" << b;
    }
    return result;
}

} // namespace ssu
