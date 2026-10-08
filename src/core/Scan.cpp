#include "Scan.h"
#include "Log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtConcurrentMap>

using namespace Qt::StringLiterals;

namespace ssu {

QList<ScannedGame> scanLibraries(const QList<Game> &games, const Catalogue &catalogue, LibraryRecords *store)
{
    // The store is only read while the tasks run, and updated afterwards.
    const LibraryScanner scanner(catalogue, store);
    const QList<ScannedGame> out = QtConcurrent::blockingMapped(games, [&](const Game &g) {
        const LogScope scope(g.name, g.folder);
        return ScannedGame{g, scanner.scan(g.folder)};
    });
    if (store) {
        for (const ScannedGame &s : out)
            store->replaceGame(s.libraries.root, s.libraries.records);
        store->save();
    }
    return out;
}

namespace {

constexpr int Format = 1;

QJsonValue versionValue(const std::optional<Version> &v)
{
    return v ? QJsonValue(v->toString()) : QJsonValue();
}

QJsonObject toJson(const ScannedGame &s)
{
    const Game &g = s.game;
    QJsonArray alsoIn;
    for (Launcher l : g.alsoIn)
        alsoIn.append(int(l));
    QJsonArray files;
    for (const LibraryFile &f : s.libraries.files) {
        QJsonObject o{{"path"_L1, f.relativePath}, {"size"_L1, f.size}, {"modified"_L1, f.modified}};
        if (f.version)
            o.insert("version"_L1, versionValue(f.version));
        if (!f.versionError.isEmpty())
            o.insert("versionError"_L1, f.versionError);
        if (f.original) {
            o.insert("original"_L1, versionValue(f.original));
            o.insert("originalSource"_L1, f.originalSource);
        }
        if (f.wentDownFrom)
            o.insert("wentDownFrom"_L1, versionValue(f.wentDownFrom));
        if (f.developmentBuild)
            o.insert("developmentBuild"_L1, true);
        files.append(o);
    }
    QJsonObject game{
        {"name"_L1, g.name},
        {"launcher"_L1, int(g.launcher)},
        {"store"_L1, g.store},
        {"storeId"_L1, g.storeId},
        {"folder"_L1, g.folder},
        {"platform"_L1, int(g.platform)},
        {"compatTool"_L1, g.compatTool},
        {"alsoIn"_L1, alsoIn},
        {"sharedStoreIds"_L1, QJsonArray::fromStringList(g.sharedStoreIds)},
        {"root"_L1, s.libraries.root},
        {"changedByGameUpdate"_L1, s.libraries.changedByGameUpdate},
        {"files"_L1, files},
    };
    if (!s.libraries.antiCheatFiles.isEmpty())
        game.insert("antiCheatFiles"_L1, QJsonArray::fromStringList(s.libraries.antiCheatFiles));
    return game;
}

ScannedGame fromJson(const QJsonObject &o, const Catalogue &catalogue)
{
    ScannedGame s;
    Game &g = s.game;
    g.name = o.value("name"_L1).toString();
    g.launcher = Launcher(o.value("launcher"_L1).toInt());
    g.store = o.value("store"_L1).toString();
    g.storeId = o.value("storeId"_L1).toString();
    g.folder = o.value("folder"_L1).toString();
    g.platform = Platform(o.value("platform"_L1).toInt());
    g.compatTool = o.value("compatTool"_L1).toString();
    for (const QJsonValue &v : o.value("alsoIn"_L1).toArray())
        g.alsoIn.append(Launcher(v.toInt()));
    for (const QJsonValue &v : o.value("sharedStoreIds"_L1).toArray())
        g.sharedStoreIds.append(v.toString());
    s.libraries.root = o.value("root"_L1).toString();
    s.libraries.changedByGameUpdate = o.value("changedByGameUpdate"_L1).toBool();
    for (const QJsonValue &v : o.value("files"_L1).toArray()) {
        const QJsonObject fo = v.toObject();
        LibraryFile f;
        f.relativePath = fo.value("path"_L1).toString();
        // Matched again: a newer catalogue may have dropped the name.
        f.entry = catalogue.match(f.relativePath.section(u'/', -1));
        if (!f.entry)
            continue;
        f.size = fo.value("size"_L1).toInteger();
        f.modified = fo.value("modified"_L1).toInteger();
        f.version = Version::fromString(fo.value("version"_L1).toString());
        f.versionError = fo.value("versionError"_L1).toString();
        f.original = Version::fromString(fo.value("original"_L1).toString());
        f.originalSource = fo.value("originalSource"_L1).toString();
        f.wentDownFrom = Version::fromString(fo.value("wentDownFrom"_L1).toString());
        f.developmentBuild = fo.value("developmentBuild"_L1).toBool();
        s.libraries.files.append(std::move(f));
    }
    for (const QJsonValue &v : o.value("antiCheatFiles"_L1).toArray())
        s.libraries.antiCheatFiles.append(v.toString());
    return s;
}

} // namespace

QString LastScan::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/last-scan.json"_s;
}

bool LastScan::save(const QString &path) const
{
    QJsonArray list;
    for (const ScannedGame &s : games)
        list.append(toJson(s));
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path); // written whole or not at all
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(lcApp).noquote() << "Can't save" << path << ":" << file.errorString();
        return false;
    }
    const QJsonObject root{{"format"_L1, Format}, {"time"_L1, time.toString(Qt::ISODateWithMs)}, {"games"_L1, list}};
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    return file.commit();
}

std::optional<LastScan> LastScan::load(const QString &path, const Catalogue &catalogue)
{
    QFile file(path);
    if (!file.exists())
        return std::nullopt;
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcApp).noquote() << "Can't open" << path << ":" << file.errorString();
        return std::nullopt;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value("format"_L1).toInt() != Format) {
        qCWarning(lcApp).noquote() << "Ignoring unreadable" << path;
        return std::nullopt;
    }
    LastScan scan;
    scan.time = QDateTime::fromString(root.value("time"_L1).toString(), Qt::ISODateWithMs);
    for (const QJsonValue &v : root.value("games"_L1).toArray())
        scan.games.append(fromJson(v.toObject(), catalogue));
    return scan;
}

} // namespace ssu
