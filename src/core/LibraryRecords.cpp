#include "LibraryRecords.h"
#include "Log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace ssu {

QString LibraryRecords::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/libraries.json"_s;
}

bool LibraryRecords::load()
{
    m_records.clear();
    QFile file(m_path);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't open" << m_path << ":" << file.errorString();
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value("format"_L1).toInt() != 1) {
        qCWarning(lcLibraries).noquote() << "Ignoring unreadable" << m_path;
        return false;
    }
    const QJsonObject files = root.value("files"_L1).toObject();
    for (auto it = files.begin(); it != files.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        LibraryRecord r;
        r.size = o.value("size"_L1).toInteger();
        r.modified = o.value("modified"_L1).toInteger();
        r.version = Version::fromString(o.value("version"_L1).toString());
        r.original = Version::fromString(o.value("original"_L1).toString());
        r.originalSource = o.value("originalSource"_L1).toString();
        r.installedBySsu = o.value("installedBySsu"_L1).toBool();
        // Absent in records saved before spec 07 (or not read yet): read it at the next scan.
        const QJsonValue development = o.value("developmentBuild"_L1);
        r.developmentBuild = development.toBool();
        r.developmentBuildUnread = !development.isBool();
        m_records.insert(it.key(), r);
    }
    return true;
}

bool LibraryRecords::save() const
{
    QJsonObject files;
    for (auto it = m_records.cbegin(); it != m_records.cend(); ++it) {
        const LibraryRecord &r = it.value();
        QJsonObject o{{"size"_L1, r.size}, {"modified"_L1, r.modified}};
        if (r.version)
            o.insert("version"_L1, r.version->toString());
        if (r.original)
            o.insert("original"_L1, r.original->toString());
        if (!r.originalSource.isEmpty())
            o.insert("originalSource"_L1, r.originalSource);
        if (r.installedBySsu)
            o.insert("installedBySsu"_L1, true);
        if (!r.developmentBuildUnread)
            o.insert("developmentBuild"_L1, r.developmentBuild);
        files.insert(it.key(), o);
    }
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path); // written whole or not at all
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't save" << m_path << ":" << file.errorString();
        return false;
    }
    file.write(QJsonDocument(QJsonObject{{"format"_L1, 1}, {"files"_L1, files}}).toJson(QJsonDocument::Indented));
    return file.commit();
}

const LibraryRecord *LibraryRecords::find(const QString &file) const
{
    const auto it = m_records.constFind(file);
    return it == m_records.cend() ? nullptr : &*it;
}

void LibraryRecords::replaceGame(const QString &gameFolder, const QHash<QString, LibraryRecord> &records)
{
    const QString prefix = gameFolder + u'/';
    m_records.removeIf([&](const auto &it) { return it.key().startsWith(prefix); });
    m_records.insert(records);
}

void LibraryRecords::recordWrite(const QString &file, qint64 size, qint64 modified,
                                 const std::optional<Version> &version, bool installedBySsu)
{
    LibraryRecord &r = m_records[file];
    r.size = size;
    r.modified = modified;
    r.version = version;
    r.installedBySsu = installedBySsu;
    // A file from the library store is a release build (spec 05 S4.4); an
    // original put back may be a development build: read at the next scan.
    r.developmentBuild = false;
    r.developmentBuildUnread = !installedBySsu;
}

} // namespace ssu
