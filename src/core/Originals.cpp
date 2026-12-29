#include "Originals.h"
#include "Log.h"
#include "PeVersion.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

#include <filesystem>
#include <system_error>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

QJsonObject toJson(const KeptOriginal &o)
{
    QJsonObject j{{"path"_L1, o.relativePath}, {"source"_L1, o.source}};
    if (o.absent) {
        j.insert("absent"_L1, true);
    } else {
        j.insert("sha256"_L1, o.sha256);
        j.insert("size"_L1, o.size);
        j.insert("modified"_L1, o.modified);
        j.insert("permissions"_L1, int(o.permissions.toInt()));
        if (o.version)
            j.insert("version"_L1, o.version->toString());
    }
    if (!o.installedSha256.isEmpty()) {
        j.insert("installedSha256"_L1, o.installedSha256);
        j.insert("installedSize"_L1, o.installedSize);
        j.insert("installedModified"_L1, o.installedModified);
    }
    return j;
}

std::optional<KeptOriginal> fromJson(const QJsonObject &j)
{
    KeptOriginal o;
    o.relativePath = j.value("path"_L1).toString();
    o.source = j.value("source"_L1).toString();
    o.absent = j.value("absent"_L1).toBool();
    o.sha256 = j.value("sha256"_L1).toString();
    o.size = j.value("size"_L1).toInteger();
    o.modified = j.value("modified"_L1).toInteger();
    o.permissions = QFileDevice::Permissions::fromInt(j.value("permissions"_L1).toInt());
    o.version = Version::fromString(j.value("version"_L1).toString());
    o.installedSha256 = j.value("installedSha256"_L1).toString();
    o.installedSize = j.value("installedSize"_L1).toInteger();
    o.installedModified = j.value("installedModified"_L1).toInteger();
    if (!isSafeRelativePath(o.relativePath) || (!o.absent && o.sha256.size() != 64))
        return std::nullopt;
    return o;
}

// The DLSS Updater backup of a library: "<name>.dlsss" beside "<name>.dll" (spec 03 L6).
QString dlssUpdaterBackup(const QString &file)
{
    if (!file.endsWith(".dll"_L1, Qt::CaseInsensitive))
        return {};
    const QString backup = file.chopped(4) + u".dlsss"_s;
    return QFileInfo(backup).isFile() ? backup : QString();
}

} // namespace

QString fileSha256(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

bool isSafeRelativePath(const QString &relativePath)
{
    if (relativePath.isEmpty() || relativePath.startsWith(u'/') || relativePath.contains(u'\\'))
        return false;
    const QStringList parts = relativePath.split(u'/');
    return std::ranges::none_of(parts, [](const QString &p) { return p.isEmpty() || p == "."_L1 || p == ".."_L1; });
}

Originals::Originals(QString root, bool hardLinks) : m_root(std::move(root)), m_hardLinks(hardLinks) {}

QString Originals::defaultRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/originals"_s;
}

QString Originals::indexPath() const
{
    return m_root + u"/index.json"_s;
}

QString Originals::filePath(const KeptOriginal &original) const
{
    return m_root + u"/files/"_s + original.sha256;
}

bool Originals::load()
{
    QMutexLocker lock(&m_mutex);
    m_games.clear();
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
    const QJsonObject games = root.value("games"_L1).toObject();
    for (auto it = games.begin(); it != games.end(); ++it) {
        QList<KeptOriginal> list;
        for (const QJsonValue &v : it.value().toArray()) {
            if (auto o = fromJson(v.toObject()))
                list.append(*o);
        }
        if (!list.isEmpty())
            m_games.insert(it.key(), list);
    }
    return true;
}

bool Originals::save() const
{
    QMutexLocker lock(&m_mutex);
    return saveLocked();
}

bool Originals::saveLocked() const
{
    QJsonObject games;
    for (auto it = m_games.begin(); it != m_games.end(); ++it) {
        QJsonArray list;
        for (const KeptOriginal &o : it.value())
            list.append(toJson(o));
        games.insert(it.key(), list);
    }
    QDir().mkpath(m_root);
    QSaveFile file(indexPath());
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(QJsonObject{{"format"_L1, 1}, {"games"_L1, games}}).toJson());
    return file.commit();
}

std::optional<KeptOriginal> Originals::find(const QString &gameKey, const QString &relativePath) const
{
    QMutexLocker lock(&m_mutex);
    for (const KeptOriginal &o : m_games.value(gameKey)) {
        if (o.relativePath == relativePath)
            return o;
    }
    return std::nullopt;
}

KeptOriginal *Originals::findLocked(const QString &gameKey, const QString &relativePath)
{
    const auto it = m_games.find(gameKey);
    if (it == m_games.end())
        return nullptr;
    for (KeptOriginal &o : *it) {
        if (o.relativePath == relativePath)
            return &o;
    }
    return nullptr;
}

QList<KeptOriginal> Originals::forGame(const QString &gameKey) const
{
    QMutexLocker lock(&m_mutex);
    return m_games.value(gameKey);
}

QStringList Originals::games() const
{
    QMutexLocker lock(&m_mutex);
    return m_games.keys();
}

QString Originals::store(const QString &source, QString *error)
{
    const QString files = m_root + u"/files"_s;
    QDir().mkpath(files);
    const QString incoming = files + u"/.incoming-"_s + QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool placed = false;
    if (m_hardLinks) {
        std::error_code ec;
        std::filesystem::create_hard_link(source.toStdString(), incoming.toStdString(), ec);
        placed = !ec;
        if (ec && ec != std::errc::cross_device_link && ec != std::errc::operation_not_permitted) {
            if (error)
                *error = u"can't link %1: %2"_s.arg(source, QString::fromStdString(ec.message()));
            return {};
        }
    }
    if (!placed && !QFile::copy(source, incoming)) {
        if (error)
            *error = u"can't copy %1 into %2"_s.arg(source, files);
        QFile::remove(incoming);
        return {};
    }
    const QString sha = fileSha256(incoming);
    if (sha.isEmpty()) {
        if (error)
            *error = u"can't read the kept copy of %1"_s.arg(source);
        QFile::remove(incoming);
        return {};
    }
    const QString target = files + u'/' + sha;
    if (QFileInfo::exists(target)) {
        QFile::remove(incoming); // stored once per content
    } else {
        std::error_code ec;
        std::filesystem::rename(incoming.toStdString(), target.toStdString(), ec);
        if (ec) {
            if (error)
                *error = u"can't store %1: %2"_s.arg(source, QString::fromStdString(ec.message()));
            QFile::remove(incoming);
            return {};
        }
    }
    return sha;
}

bool Originals::keep(const QString &gameKey, const QString &gameFolder, const QString &relativePath, QString *error)
{
    if (!isSafeRelativePath(relativePath)) {
        if (error)
            *error = u"unsafe path %1"_s.arg(relativePath);
        return false;
    }
    QMutexLocker lock(&m_mutex);
    if (findLocked(gameKey, relativePath))
        return true;

    const QString live = gameFolder + u'/' + relativePath;
    KeptOriginal kept;
    kept.relativePath = relativePath;
    QString source = dlssUpdaterBackup(live);
    if (!source.isEmpty()) {
        kept.source = u"DLSS Updater backup"_s;
    } else if (QFileInfo(live).isFile()) {
        source = live;
        kept.source = u"game"_s;
    } else {
        kept.absent = true;
        kept.source = u"game"_s;
    }
    if (!kept.absent) {
        const QFileInfo info(source);
        kept.size = info.size();
        kept.modified = info.lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
        kept.permissions = QFile::permissions(source);
        kept.version = readPeVersionFile(source).version;
        kept.sha256 = store(source, error);
        if (kept.sha256.isEmpty())
            return false;
        // The source must still be what was stored (V4: checked, or no change).
        if (fileSha256(source) != kept.sha256) {
            if (error)
                *error = u"%1 changed while it was being kept"_s.arg(source);
            return false;
        }
    }
    m_games[gameKey].append(kept);
    if (!saveLocked()) {
        m_games[gameKey].removeLast();
        if (error)
            *error = u"can't save %1"_s.arg(indexPath());
        return false;
    }
    return true;
}

bool Originals::replace(const QString &gameKey, const QString &gameFolder, const QString &relativePath, QString *error)
{
    if (!isSafeRelativePath(relativePath)) {
        if (error)
            *error = u"unsafe path %1"_s.arg(relativePath);
        return false;
    }
    // The game's new file is what it ships now; a .dlsss beside it no longer
    // describes it, so keep the live file itself.
    const QString live = gameFolder + u'/' + relativePath;
    QMutexLocker lock(&m_mutex);
    const auto previous = [&] {
        const auto it = m_games.find(gameKey);
        if (it != m_games.end())
            it->removeIf([&](const KeptOriginal &o) { return o.relativePath == relativePath; });
    };
    KeptOriginal kept;
    kept.relativePath = relativePath;
    kept.source = u"game"_s;
    if (QFileInfo(live).isFile()) {
        const QFileInfo info(live);
        kept.size = info.size();
        kept.modified = info.lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
        kept.permissions = QFile::permissions(live);
        kept.version = readPeVersionFile(live).version;
        kept.sha256 = store(live, error);
        if (kept.sha256.isEmpty())
            return false;
    } else {
        kept.absent = true;
    }
    previous(); // only once the new original is safely stored
    m_games[gameKey].append(kept);
    collectGarbageLocked();
    return saveLocked();
}

bool Originals::changedByOthers(const QString &gameKey, const QString &relativePath, qint64 size, qint64 modified) const
{
    const auto original = find(gameKey, relativePath);
    if (!original)
        return false;
    if (!original->installedSha256.isEmpty())
        return size != original->installedSize || modified != original->installedModified;
    if (original->absent)
        return size >= 0;
    return size != original->size || modified != original->modified;
}

void Originals::setInstalled(const QString &gameKey, const QString &relativePath, const QString &sha256, qint64 size,
                             qint64 modified)
{
    QMutexLocker lock(&m_mutex);
    if (KeptOriginal *o = findLocked(gameKey, relativePath)) {
        o->installedSha256 = sha256;
        o->installedSize = sha256.isEmpty() ? 0 : size;
        o->installedModified = sha256.isEmpty() ? 0 : modified;
        saveLocked();
    }
}

bool Originals::check(const KeptOriginal &original, QString *error) const
{
    if (original.absent)
        return true;
    if (fileSha256(filePath(original)) == original.sha256)
        return true;
    if (error)
        *error = u"the kept original of %1 is damaged or missing"_s.arg(original.relativePath);
    return false;
}

void Originals::renameGame(const QString &from, const QString &to)
{
    QMutexLocker lock(&m_mutex);
    if (from == to || m_games.contains(to))
        return;
    const auto it = m_games.find(from);
    if (it == m_games.end())
        return;
    m_games.insert(to, *it);
    m_games.erase(it);
    saveLocked();
}

void Originals::release(const QString &gameKey)
{
    QMutexLocker lock(&m_mutex);
    if (m_games.remove(gameKey) == 0)
        return;
    collectGarbageLocked();
    saveLocked();
}

void Originals::collectGarbageLocked()
{
    QSet<QString> used;
    for (const QList<KeptOriginal> &list : std::as_const(m_games)) {
        for (const KeptOriginal &o : list) {
            if (!o.absent)
                used.insert(o.sha256);
        }
    }
    const QDir files(m_root + u"/files"_s);
    for (const QString &name : files.entryList(QDir::Files | QDir::Hidden)) {
        if (!used.contains(name))
            QFile::remove(files.filePath(name));
    }
}

} // namespace ssu
