#include "LibraryStore.h"
#include "Log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

QJsonObject toJson(const StoredLibrary &e)
{
    QJsonObject o{{"name"_L1, e.name},
                  {"version"_L1, e.version.toString()},
                  {"sha"_L1, e.sha},
                  {"size"_L1, e.size},
                  {"repository"_L1, e.repository},
                  {"tag"_L1, e.tag},
                  {"added"_L1, e.added.toString(Qt::ISODate)}};
    if (e.inSet)
        o.insert("inSet"_L1, true);
    return o;
}

std::optional<StoredLibrary> storedFromJson(const QJsonObject &o)
{
    StoredLibrary e;
    e.name = o.value("name"_L1).toString();
    const auto version = Version::fromString(o.value("version"_L1).toString());
    if (e.name.isEmpty() || !version)
        return std::nullopt;
    e.version = *version;
    e.sha = o.value("sha"_L1).toString();
    e.size = o.value("size"_L1).toInteger();
    e.repository = o.value("repository"_L1).toString();
    e.tag = o.value("tag"_L1).toString();
    e.inSet = o.value("inSet"_L1).toBool();
    e.added = QDateTime::fromString(o.value("added"_L1).toString(), Qt::ISODate);
    return e;
}

// A name that can't leave its folder: catalogue names are plain file names.
bool safeName(const QString &name)
{
    return !name.isEmpty() && !name.contains(u'/') && !name.contains(u'\\') && name != "."_L1 && name != ".."_L1;
}

} // namespace

LibraryStore::LibraryStore(QString root) : m_root(std::move(root)) {}

QString LibraryStore::defaultRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/libraries"_s;
}

QString LibraryStore::incomingFolder() const
{
    return m_root + u"/.incoming"_s;
}

QString LibraryStore::indexPath() const
{
    return m_root + u"/index.json"_s;
}

QString LibraryStore::filePath(const StoredLibrary &entry) const
{
    return u"%1/%2/%3/%2"_s.arg(m_root, entry.name, entry.version.toString());
}

bool LibraryStore::load()
{
    QMutexLocker lock(&m_mutex);
    m_entries.clear();
    m_versions.clear();
    m_repositories.clear();
    QFile file(indexPath());
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't open" << indexPath() << ":" << file.errorString();
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value("format"_L1).toInt() != 1) {
        qCWarning(lcLibraries).noquote() << "Ignoring unreadable" << indexPath();
        return false;
    }
    for (const QJsonValue &v : root.value("stored"_L1).toArray()) {
        if (auto e = storedFromJson(v.toObject()); e && safeName(e->name) && QFileInfo::exists(filePath(*e)))
            m_entries.append(*e);
    }
    const QJsonObject versions = root.value("versions"_L1).toObject();
    for (auto it = versions.begin(); it != versions.end(); ++it) {
        if (const auto v = Version::fromString(it.value().toString()))
            m_versions.insert(it.key(), *v);
    }
    const QJsonObject repositories = root.value("repositories"_L1).toObject();
    for (auto it = repositories.begin(); it != repositories.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        RepositoryState state;
        state.tagsEtag = o.value("tagsEtag"_L1).toString().toUtf8();
        for (const QJsonValue &t : o.value("tags"_L1).toArray())
            state.tags.append(t.toString());
        const QJsonObject listings = o.value("listings"_L1).toObject();
        for (auto l = listings.begin(); l != listings.end(); ++l) {
            QHash<QString, ListedFile> files;
            const QJsonObject fo = l.value().toObject();
            for (auto f = fo.begin(); f != fo.end(); ++f) {
                const QJsonObject x = f.value().toObject();
                files.insert(f.key(), {x.value("path"_L1).toString(), x.value("sha"_L1).toString(),
                                       x.value("size"_L1).toInteger()});
            }
            state.listings.insert(l.key(), files);
        }
        m_repositories.insert(it.key(), state);
    }
    return true;
}

bool LibraryStore::save() const
{
    QMutexLocker lock(&m_mutex);
    return saveLocked();
}

bool LibraryStore::saveLocked() const
{
    QJsonArray stored;
    for (const StoredLibrary &e : m_entries)
        stored.append(toJson(e));
    QJsonObject versions;
    for (auto it = m_versions.cbegin(); it != m_versions.cend(); ++it)
        versions.insert(it.key(), it.value().toString());
    QJsonObject repositories;
    for (auto it = m_repositories.cbegin(); it != m_repositories.cend(); ++it) {
        QJsonObject listings;
        for (auto l = it->listings.cbegin(); l != it->listings.cend(); ++l) {
            QJsonObject files;
            for (auto f = l->cbegin(); f != l->cend(); ++f)
                files.insert(f.key(), QJsonObject{{"path"_L1, f->path}, {"sha"_L1, f->sha}, {"size"_L1, f->size}});
            listings.insert(l.key(), files);
        }
        repositories.insert(it.key(), QJsonObject{{"tagsEtag"_L1, QString::fromUtf8(it->tagsEtag)},
                                                  {"tags"_L1, QJsonArray::fromStringList(it->tags)},
                                                  {"listings"_L1, listings}});
    }
    QDir().mkpath(m_root);
    QSaveFile file(indexPath()); // written whole or not at all
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't save" << indexPath() << ":" << file.errorString();
        return false;
    }
    file.write(QJsonDocument(QJsonObject{{"format"_L1, 1},
                                         {"stored"_L1, stored},
                                         {"versions"_L1, versions},
                                         {"repositories"_L1, repositories}})
                   .toJson(QJsonDocument::Indented));
    return file.commit();
}

QList<StoredLibrary> LibraryStore::entries() const
{
    QMutexLocker lock(&m_mutex);
    return m_entries;
}

std::optional<StoredLibrary> LibraryStore::newest(const QString &name) const
{
    QMutexLocker lock(&m_mutex);
    std::optional<StoredLibrary> best;
    for (const StoredLibrary &e : m_entries) {
        if (e.name == name && (!best || e.version > best->version))
            best = e;
    }
    return best;
}

std::optional<StoredLibrary> LibraryStore::find(const QString &name, const QString &sha) const
{
    QMutexLocker lock(&m_mutex);
    for (const StoredLibrary &e : m_entries) {
        if (e.name == name && e.sha == sha)
            return e;
    }
    return std::nullopt;
}

std::optional<Version> LibraryStore::knownVersion(const QString &sha) const
{
    QMutexLocker lock(&m_mutex);
    const auto it = m_versions.constFind(sha);
    return it == m_versions.cend() ? std::nullopt : std::optional(*it);
}

void LibraryStore::rememberVersion(const QString &sha, const Version &version)
{
    QMutexLocker lock(&m_mutex);
    m_versions.insert(sha, version);
}

RepositoryState LibraryStore::repository(const QString &name) const
{
    QMutexLocker lock(&m_mutex);
    return m_repositories.value(name);
}

void LibraryStore::setRepository(const QString &name, const RepositoryState &state)
{
    QMutexLocker lock(&m_mutex);
    m_repositories.insert(name, state);
}

bool LibraryStore::add(const StoredLibrary &entry, const QString &verifiedFile, QString *error)
{
    QMutexLocker lock(&m_mutex);
    auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!safeName(entry.name))
        return fail(u"invalid library name"_s);
    const QString target = filePath(entry);
    if (!QDir().mkpath(QFileInfo(target).path()))
        return fail(u"can't create %1"_s.arg(QFileInfo(target).path()));
    QFile::remove(target); // a leftover of an earlier, unrecorded add
    if (!QFile::rename(verifiedFile, target))
        return fail(u"can't move the file into the store"_s);
    m_entries.removeIf([&](const StoredLibrary &e) { return e.name == entry.name && e.version == entry.version; });
    m_entries.append(entry);
    if (!saveLocked())
        return fail(u"can't save the store's index"_s);
    return true;
}

QList<StoredLibrary> LibraryStore::prune(const QHash<QString, QSet<Version>> &inUse)
{
    QMutexLocker lock(&m_mutex);
    QHash<QString, Version> newestByName;
    for (const StoredLibrary &e : std::as_const(m_entries)) {
        auto it = newestByName.find(e.name);
        if (it == newestByName.end())
            newestByName.insert(e.name, e.version);
        else if (e.version > *it)
            *it = e.version;
    }
    QList<StoredLibrary> removed;
    m_entries.removeIf([&](const StoredLibrary &e) {
        if (e.version == newestByName.value(e.name) || inUse.value(e.name).contains(e.version))
            return false;
        const QString path = filePath(e);
        QFile::remove(path);
        QDir().rmdir(QFileInfo(path).path()); // the version folder, once empty
        removed.append(e);
        return true;
    });
    if (!removed.isEmpty())
        saveLocked();
    return removed;
}

} // namespace ssu
