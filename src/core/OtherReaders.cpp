#include "OtherReaders.h"
#include "KeyValues.h"
#include "Log.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// Parses a JSON file; logs a warning and returns null if it can't.
QJsonDocument readJson(const QString &path, QStringView launcher)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcDiscovery).noquote() << launcher << ": can't open" << path << ":" << file.errorString();
        return {};
    }
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (doc.isNull())
        qCWarning(lcDiscovery).noquote() << launcher << ": can't read" << path << ":" << error.errorString();
    return doc;
}

Platform platformFrom(const QString &name)
{
    if (name.compare(u"windows", Qt::CaseInsensitive) == 0)
        return Platform::Windows;
    if (name.compare(u"linux", Qt::CaseInsensitive) == 0)
        return Platform::Native;
    return Platform::Unknown;
}

// Sets g.folder to the canonical folder, or logs and returns false.
bool resolveFolder(Game &g, const QString &folder, QStringView launcher)
{
    const QString canonical = QFileInfo(folder).canonicalFilePath();
    if (folder.isEmpty() || canonical.isEmpty() || !QFileInfo(canonical).isDir()) {
        qCWarning(lcDiscovery).noquote() << launcher << ":" << g.name << "folder missing:" << folder;
        return false;
    }
    g.folder = canonical;
    return true;
}

} // namespace

// ---- Heroic ---------------------------------------------------------------

QList<Game> HeroicReader::read()
{
    m_watch.clear();
    m_installFolders.clear();
    QList<Game> games;
    for (const QString &config : existingFolders({home(u".config/heroic"), home(u".var/app/com.heroicgameslauncher.hgl/config/heroic")}))
        readConfig(config, games);
    return games;
}

void HeroicReader::readConfig(const QString &config, QList<Game> &games)
{
    const QDir dir(config);
    const QString label = u"Heroic"_s;

    // Defaults: Wine/Proton and install folder.
    QString defaultWine;
    const QString configFile = dir.filePath(u"config.json"_s);
    if (QFileInfo::exists(configFile)) {
        const QJsonObject defaults = readJson(configFile, label).object().value("defaultSettings"_L1).toObject();
        defaultWine = defaults.value("wineVersion"_L1).toObject().value("name"_L1).toString();
        const QString installPath = defaults.value("defaultInstallPath"_L1).toString();
        if (!installPath.isEmpty())
            m_installFolders << installPath;
        m_watch << configFile;
    }
    auto wineFor = [&](const QString &appName) {
        const QString path = dir.filePath(u"GamesConfig/%1.json"_s.arg(appName));
        if (QFileInfo::exists(path)) {
            const QJsonObject settings = readJson(path, label).object().value(appName).toObject();
            const QString name = settings.value("wineVersion"_L1).toObject().value("name"_L1).toString();
            if (!name.isEmpty())
                return name;
        }
        return defaultWine;
    };
    // Titles from Heroic's library caches, for stores whose installed list has none.
    auto titles = [&](const QString &file, QLatin1StringView listKey) {
        QHash<QString, QString> out;
        const QString path = dir.filePath(file);
        if (!QFileInfo::exists(path))
            return out;
        for (const QJsonValue &v : readJson(path, label).object().value(listKey).toArray()) {
            const QJsonObject o = v.toObject();
            out.insert(o.value("app_name"_L1).toString(), o.value("title"_L1).toString());
        }
        return out;
    };
    auto add = [&](Game g, const QString &folder, const QString &platform) {
        g.launcher = Launcher::Heroic;
        if (g.name.isEmpty())
            g.name = QFileInfo(folder).fileName();
        g.platform = platformFrom(platform);
        if (g.platform == Platform::Windows)
            g.compatTool = wineFor(g.storeId);
        if (resolveFolder(g, folder, label))
            games.append(std::move(g));
    };

    // Epic, through legendary. Newer Heroic keeps legendary's files under its
    // own config; older versions used ~/.config/legendary.
    for (const QString &path : {dir.filePath(u"legendaryConfig/legendary/installed.json"_s), home(u".config/legendary/installed.json")}) {
        if (!QFileInfo::exists(path))
            continue;
        m_watch << path;
        const QJsonObject installed = readJson(path, label).object();
        for (auto it = installed.begin(); it != installed.end(); ++it) {
            const QJsonObject o = it.value().toObject();
            if (o.value("is_dlc"_L1).toBool())
                continue;
            Game g;
            g.store = u"Epic"_s;
            g.storeId = o.value("app_name"_L1).toString(it.key());
            g.name = o.value("title"_L1).toString();
            add(g, o.value("install_path"_L1).toString(), o.value("platform"_L1).toString());
        }
    }

    // GOG.
    const QString gogPath = dir.filePath(u"gog_store/installed.json"_s);
    if (QFileInfo::exists(gogPath)) {
        m_watch << gogPath;
        const auto gogTitles = titles(u"store_cache/gog_library.json"_s, "games"_L1);
        for (const QJsonValue &v : readJson(gogPath, label).object().value("installed"_L1).toArray()) {
            const QJsonObject o = v.toObject();
            if (o.value("is_dlc"_L1).toBool())
                continue;
            Game g;
            g.store = u"GOG"_s;
            g.storeId = o.value("appName"_L1).toString();
            g.name = gogTitles.value(g.storeId);
            add(g, o.value("install_path"_L1).toString(), o.value("platform"_L1).toString());
        }
    }

    // Amazon, through nile.
    const QString nilePath = dir.filePath(u"nile_config/nile/installed.json"_s);
    if (QFileInfo::exists(nilePath)) {
        m_watch << nilePath;
        const auto nileTitles = titles(u"store_cache/nile_library.json"_s, "library"_L1);
        for (const QJsonValue &v : readJson(nilePath, label).array()) {
            const QJsonObject o = v.toObject();
            Game g;
            g.store = u"Amazon"_s;
            g.storeId = o.value("id"_L1).toString();
            g.name = nileTitles.value(g.storeId);
            add(g, o.value("path"_L1).toString(), u"windows"_s); // Amazon games are Windows only
        }
    }

    // Sideloaded.
    const QString sideloadPath = dir.filePath(u"sideload_apps/library.json"_s);
    if (QFileInfo::exists(sideloadPath)) {
        m_watch << sideloadPath;
        for (const QJsonValue &v : readJson(sideloadPath, label).object().value("games"_L1).toArray()) {
            const QJsonObject o = v.toObject();
            if (!o.value("is_installed"_L1).toBool(true))
                continue;
            const QJsonObject install = o.value("install"_L1).toObject();
            Game g;
            g.store = u"Sideloaded"_s;
            g.storeId = o.value("app_name"_L1).toString();
            g.name = o.value("title"_L1).toString();
            QString folder = o.value("folder_name"_L1).toString();
            if (folder.isEmpty())
                folder = QFileInfo(install.value("executable"_L1).toString()).path();
            add(g, folder, install.value("platform"_L1).toString());
        }
    }
    if (QFileInfo::exists(dir.filePath(u"GamesConfig"_s)))
        m_watch << dir.filePath(u"GamesConfig"_s);
}

// ---- Lutris ---------------------------------------------------------------

QList<Game> LutrisReader::read()
{
    m_watch.clear();
    QList<Game> games;
    const QStringList dataDirs = existingFolders({home(u".local/share/lutris"), home(u".var/app/net.lutris.Lutris/data/lutris")});
    for (const QString &data : dataDirs) {
        const QString dbPath = data + u"/pga.db"_s;
        if (!QFileInfo::exists(dbPath))
            continue;
        m_watch << dbPath;
        // Game configs moved from ~/.config/lutris/games to the data folder in newer Lutris.
        const QStringList configDirs{data + u"/games"_s,
                                     data.contains(u"/.var/app/"_s) ? home(u".var/app/net.lutris.Lutris/config/lutris/games")
                                                                   : home(u".config/lutris/games")};

        const QString connection = u"ssu-lutris-"_s + QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
            db.setDatabaseName(dbPath);
            db.setConnectOptions(u"QSQLITE_OPEN_READONLY"_s);
            if (!db.open()) {
                qCWarning(lcDiscovery).noquote() << "Lutris: can't open" << dbPath << ":" << db.lastError().text();
            } else {
                QSqlQuery q(db);
                if (!q.exec(u"SELECT name, slug, runner, platform, directory, configpath, service, service_id "
                            "FROM games WHERE installed = 1"_s)) {
                    qCWarning(lcDiscovery).noquote() << "Lutris: can't read" << dbPath << ":" << q.lastError().text();
                }
                while (q.next()) {
                    Game g;
                    g.launcher = Launcher::Lutris;
                    g.name = q.value(0).toString();
                    g.storeId = q.value(1).toString();
                    const QString runner = q.value(2).toString();
                    const QString directory = q.value(4).toString();
                    const QString configPath = q.value(5).toString();
                    const QString service = q.value(6).toString();
                    const QString serviceId = q.value(7).toString();

                    if (runner == u"steam") {
                        // Runs through Steam and has no folder of its own.
                        g.linkedSteamAppId = service == u"steam" && !serviceId.isEmpty()
                            ? serviceId : configPath.section(u'-', 1, 1);
                        games.append(std::move(g));
                        continue;
                    }

                    std::optional<KvNode> yml;
                    for (const QString &configDir : configDirs) {
                        const QString path = configDir + u'/' + configPath + u".yml"_s;
                        if (!configPath.isEmpty() && QFileInfo::exists(path)) {
                            yml = readKeyValuesFile(path, parseSimpleYaml);
                            break;
                        }
                    }
                    QString folder = directory;
                    if (folder.isEmpty() && yml) {
                        const QString exe = yml->find({u"game", u"exe"}) ? yml->find({u"game", u"exe"})->value : QString();
                        if (!exe.isEmpty())
                            folder = QFileInfo(exe).path();
                    }
                    if (runner == u"wine") {
                        g.platform = Platform::Windows;
                        const KvNode *version = yml ? yml->find({u"wine", u"version"}) : nullptr;
                        g.compatTool = version && !version->value.isEmpty() ? version->value : u"Lutris default"_s;
                    } else if (runner == u"linux") {
                        g.platform = Platform::Native;
                    }
                    if (resolveFolder(g, folder, u"Lutris"))
                        games.append(std::move(g));
                }
            }
        }
        QSqlDatabase::removeDatabase(connection);
    }
    return games;
}

// ---- Bottles --------------------------------------------------------------

QList<Game> BottlesReader::read()
{
    m_watch.clear();
    QList<Game> games;
    for (const QString &root : existingFolders({home(u".var/app/com.usebottles.bottles/data/bottles/bottles"),
                                                home(u".local/share/bottles/bottles")})) {
        m_watch << root;
        const QDir dir(root);
        for (const QString &bottle : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString path = dir.filePath(bottle + u"/bottle.yml"_s);
            if (!QFileInfo::exists(path))
                continue;
            m_watch << path;
            QString error;
            const auto yml = readKeyValuesFile(path, parseSimpleYaml, &error);
            if (!yml) {
                qCWarning(lcDiscovery).noquote() << "Bottles: can't read" << path << ":" << error;
                continue;
            }
            const QString runner = yml->valueOf(u"Runner");
            const KvNode *programs = yml->child(u"External_Programs");
            if (!programs)
                continue;
            for (const KvNode &p : programs->children) {
                Game g;
                g.launcher = Launcher::Bottles;
                g.name = p.valueOf(u"name");
                g.storeId = bottle + u'/' + p.key;
                g.platform = Platform::Windows;
                g.compatTool = runner;
                QString folder = p.valueOf(u"folder");
                if (folder.isEmpty())
                    folder = QFileInfo(p.valueOf(u"path")).path();
                if (resolveFolder(g, folder, u"Bottles"))
                    games.append(std::move(g));
            }
        }
    }
    return games;
}

// ---- Faugus ---------------------------------------------------------------

QList<Game> FaugusReader::read()
{
    m_watch.clear();
    QList<Game> games;
    for (const QString &path : {home(u".config/faugus-launcher/games.json"),
                                home(u".var/app/io.github.Faugus.faugus-launcher/config/faugus-launcher/games.json")}) {
        if (!QFileInfo::exists(path))
            continue;
        m_watch << path;
        for (const QJsonValue &v : readJson(path, u"Faugus").array()) {
            const QJsonObject o = v.toObject();
            Game g;
            g.launcher = Launcher::Faugus;
            g.name = o.value("title"_L1).toString();
            g.storeId = o.value("gameid"_L1).toString();
            const QString runner = o.value("runner"_L1).toString();
            if (runner == u"Linux-Native") {
                g.platform = Platform::Native;
            } else {
                g.platform = Platform::Windows;
                g.compatTool = runner.isEmpty() ? u"Faugus default"_s : runner;
            }
            if (resolveFolder(g, QFileInfo(o.value("path"_L1).toString()).path(), u"Faugus"))
                games.append(std::move(g));
        }
    }
    return games;
}

} // namespace ssu
