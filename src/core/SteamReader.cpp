#include "SteamReader.h"
#include "Log.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace ssu {

QStringList steamRoots(const QString &home)
{
    const QDir h(home);
    QStringList out;
    for (const QString &c : {h.filePath(u".steam/steam"_s), h.filePath(u".local/share/Steam"_s),
                             h.filePath(u".var/app/com.valvesoftware.Steam/.local/share/Steam"_s),
                             h.filePath(u".var/app/com.valvesoftware.Steam/data/Steam"_s)}) {
        const QString canonical = QFileInfo(c).canonicalFilePath();
        if (!canonical.isEmpty() && QFileInfo::exists(canonical + u"/steamapps"_s) && !out.contains(canonical))
            out << canonical;
    }
    return out;
}

SteamCompatTools SteamCompatTools::read(const QString &steamRoot)
{
    SteamCompatTools tools;
    const QString path = steamRoot + u"/config/config.vdf"_s;
    if (!QFileInfo::exists(path))
        return tools;
    QString error;
    const auto root = readKeyValuesFile(path, parseTextKeyValues, &error);
    if (!root) {
        qCWarning(lcDiscovery).noquote() << "Steam: can't read" << path << ":" << error;
        return tools;
    }
    const KvNode *mapping = root->find({u"InstallConfigStore", u"Software", u"Valve", u"Steam", u"CompatToolMapping"});
    if (!mapping)
        return tools;
    for (const KvNode &app : mapping->children) {
        const QString name = app.valueOf(u"name");
        if (app.key == u"0")
            tools.defaultTool = name;
        else if (!name.isEmpty())
            tools.byAppId.insert(app.key, name);
    }
    return tools;
}

namespace {

// Steam installs its own runtimes and Proton as apps; they aren't games.
bool isSteamTool(const QString &appId, const QString &name)
{
    static const QRegularExpression tool(u"^(Proton\\b|Steam Linux Runtime|Steamworks Common Redistributables)"_s);
    return appId == u"228980" || tool.match(name).hasMatch();
}

// Compatibility tools that run a native engine instead of the Windows game.
bool isNativeTool(const QString &tool)
{
    return tool.compare(u"luxtorpeda", Qt::CaseInsensitive) == 0
        || tool.compare(u"boxtron", Qt::CaseInsensitive) == 0
        || tool.compare(u"roberta", Qt::CaseInsensitive) == 0;
}

// What the top of a game folder suggests: a Linux program (an ELF binary or
// a "#!" script) or a Windows one (.exe). Only the top level is looked at,
// and only the first bytes of each file are read.
Platform platformFromFolder(const QString &folder)
{
    bool exe = false;
    const QFileInfoList files = QDir(folder).entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &f : files) {
        if (f.suffix().compare(u"exe", Qt::CaseInsensitive) == 0) {
            exe = true;
            continue;
        }
        if (!f.isExecutable())
            continue;
        QFile file(f.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QByteArray head = file.read(4);
        if (head == "\x7f" "ELF" || head.startsWith("#!"))
            return Platform::Linux;
    }
    return exe ? Platform::PossiblyWindows : Platform::Unknown;
}

} // namespace

InstallState steamInstallState(const QString &stateFlags)
{
    // Steam's EAppState bits. Only these three describe a game Steam isn't
    // working on; every other bit (downloading, staging, validating, paused,
    // files missing, ...) and anything unreadable counts as busy.
    constexpr qulonglong UpdateRequired = 2, FullyInstalled = 4, AppRunning = 64;
    bool ok = false;
    const qulonglong flags = stateFlags.toULongLong(&ok);
    if (!ok || !(flags & FullyInstalled) || (flags & ~(UpdateRequired | FullyInstalled | AppRunning)))
        return InstallState::Busy;
    return (flags & UpdateRequired) ? InstallState::UpdatePending : InstallState::Installed;
}

std::optional<InstallState> readSteamInstallState(const QString &gameFolder, const QString &appId)
{
    if (gameFolder.isEmpty() || appId.isEmpty())
        return std::nullopt;
    QDir steamapps(gameFolder);
    if (!steamapps.cdUp() || !steamapps.cdUp())
        return std::nullopt;
    const QString path = steamapps.filePath(u"appmanifest_%1.acf"_s.arg(appId));
    if (!QFileInfo::exists(path))
        return std::nullopt;
    const auto root = readKeyValuesFile(path, parseTextKeyValues, nullptr);
    const KvNode *state = root ? root->child(u"AppState") : nullptr;
    if (!state || state->valueOf(u"appid") != appId)
        return std::nullopt;
    return steamInstallState(state->valueOf(u"StateFlags"));
}

QList<Game> SteamReader::read()
{
    m_watch.clear();
    m_common.clear();
    QList<Game> games;
    QStringList libraries;
    for (const QString &root : steamRoots(m_home)) {
        const SteamCompatTools tools = SteamCompatTools::read(root);
        m_watch << root + u"/config/config.vdf"_s;

        QStringList rootLibraries{root};
        const QString foldersFile = root + u"/steamapps/libraryfolders.vdf"_s;
        m_watch << foldersFile;
        if (QFileInfo::exists(foldersFile)) {
            QString error;
            if (const auto folders = readKeyValuesFile(foldersFile, parseTextKeyValues, &error)) {
                if (const KvNode *list = folders->child(u"libraryfolders")) {
                    for (const KvNode &entry : list->children) {
                        // Old format: "1" "/path"; current: "1" { "path" "/path" }
                        const QString path = entry.children.isEmpty() ? entry.value : entry.valueOf(u"path");
                        if (!path.isEmpty())
                            rootLibraries << path;
                    }
                }
            } else {
                qCWarning(lcDiscovery).noquote() << "Steam: can't read" << foldersFile << ":" << error;
            }
        }
        for (const QString &library : rootLibraries) {
            const QString canonical = QFileInfo(library).canonicalFilePath();
            if (canonical.isEmpty()) {
                qCWarning(lcDiscovery).noquote() << "Steam: library folder missing:" << library;
                continue;
            }
            if (libraries.contains(canonical))
                continue;
            libraries << canonical;
            readLibrary(canonical, tools, games);
        }
    }
    return games;
}

void SteamReader::readLibrary(const QString &library, const SteamCompatTools &tools, QList<Game> &games)
{
    const QDir steamapps(library + u"/steamapps"_s);
    if (!steamapps.exists()) {
        qCWarning(lcDiscovery).noquote() << "Steam: library has no steamapps folder:" << library;
        return;
    }
    m_watch << steamapps.path();
    m_common << steamapps.filePath(u"common"_s);

    const QStringList manifests = steamapps.entryList({u"appmanifest_*.acf"_s}, QDir::Files, QDir::Name);
    for (const QString &file : manifests) {
        const QString path = steamapps.filePath(file);
        m_watch << path;
        QString error;
        const auto root = readKeyValuesFile(path, parseTextKeyValues, &error);
        const KvNode *state = root ? root->child(u"AppState") : nullptr;
        if (!state) {
            qCWarning(lcDiscovery).noquote() << "Steam: can't read" << path << ":" << (error.isEmpty() ? u"no AppState"_s : error);
            continue;
        }
        Game g;
        g.launcher = Launcher::Steam;
        g.storeId = state->valueOf(u"appid");
        g.name = state->valueOf(u"name");
        const QString installDir = state->valueOf(u"installdir");
        if (g.storeId.isEmpty() || installDir.isEmpty()) {
            qCWarning(lcDiscovery).noquote() << "Steam: manifest without app ID or folder:" << path;
            continue;
        }
        if (isSteamTool(g.storeId, g.name))
            continue;
        g.folder = steamapps.filePath(u"common/"_s + installDir);
        if (!QFileInfo(g.folder).isDir()) {
            qCWarning(lcDiscovery).noquote() << "Steam:" << g.name << "folder missing:" << g.folder;
            continue;
        }
        g.installState = steamInstallState(state->valueOf(u"StateFlags"));

        // Definitely Windows: a Proton tool chosen for it, or a Proton prefix
        // (it has run under Proton). Otherwise the folder's programs decide.
        const QString mapped = tools.byAppId.value(g.storeId);
        if (!mapped.isEmpty()) {
            g.compatTool = mapped;
            g.platform = isNativeTool(mapped) ? Platform::Linux : Platform::Windows;
        } else if (QFileInfo::exists(steamapps.filePath(u"compatdata/"_s + g.storeId))) {
            g.platform = Platform::Windows;
        } else {
            g.platform = platformFromFolder(g.folder);
        }
        if (mapped.isEmpty() && (g.platform == Platform::Windows || g.platform == Platform::PossiblyWindows))
            g.compatTool = tools.defaultTool.isEmpty() ? u"Steam default"_s : tools.defaultTool;
        games.append(std::move(g));
    }
}

namespace {

QString unquote(const QString &s)
{
    if (s.size() >= 2 && s.startsWith(u'"') && s.endsWith(u'"'))
        return s.sliced(1, s.size() - 2);
    return s;
}

bool isWindowsProgram(const QString &exe)
{
    return exe.endsWith(u".exe", Qt::CaseInsensitive) || exe.endsWith(u".bat", Qt::CaseInsensitive)
        || exe.endsWith(u".msi", Qt::CaseInsensitive) || exe.endsWith(u".lnk", Qt::CaseInsensitive);
}

// Folders a shortcut may point at that are not a game's own folder, and
// would make the library search walk far too much.
bool isTooBroad(const QString &folder, const QString &home)
{
    const QString h = QFileInfo(home).canonicalFilePath();
    if (folder == u"/" || h == folder || h.startsWith(folder + u'/'))
        return true;
    for (const char16_t *system : {u"/usr", u"/bin", u"/sbin", u"/etc", u"/lib", u"/lib64", u"/app", u"/var/lib/flatpak"}) {
        const QString s = QString::fromUtf16(system);
        if (folder == s || folder.startsWith(s + u'/'))
            return true;
    }
    return false;
}

} // namespace

QList<Game> SteamShortcutReader::read()
{
    m_watch.clear();
    QList<Game> games;
    for (const QString &root : steamRoots(m_home)) {
        const SteamCompatTools tools = SteamCompatTools::read(root);
        const QDir userdata(root + u"/userdata"_s);
        for (const QString &user : userdata.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString path = userdata.filePath(user + u"/config/shortcuts.vdf"_s);
            if (!QFileInfo::exists(path))
                continue;
            m_watch << path;
            QString error;
            const auto vdf = readKeyValuesFile(path, parseBinaryKeyValues, &error);
            const KvNode *list = vdf ? vdf->child(u"shortcuts") : nullptr;
            if (!list) {
                qCWarning(lcDiscovery).noquote() << "Steam shortcuts: can't read" << path << ":" << error;
                continue;
            }
            for (const KvNode &s : list->children) {
                Game g;
                g.launcher = Launcher::SteamShortcut;
                g.storeId = s.valueOf(u"appid");
                g.name = s.valueOf(u"AppName");
                const QString exe = unquote(s.valueOf(u"Exe"));
                QString folder = unquote(s.valueOf(u"StartDir"));
                if (folder.isEmpty())
                    folder = QFileInfo(exe).path();
                const QString canonical = QFileInfo(folder).canonicalFilePath();
                if (canonical.isEmpty() || !QFileInfo(canonical).isDir()) {
                    qCWarning(lcDiscovery).noquote() << "Steam shortcut" << g.name << ": folder missing:" << folder;
                    continue;
                }
                if (isTooBroad(canonical, m_home)) {
                    qCInfo(lcDiscovery).noquote() << "Steam shortcut" << g.name << ": skipped, its folder" << canonical
                                                  << "is not a game folder";
                    continue;
                }
                g.folder = canonical;
                // A Proton tool chosen for the shortcut makes it definitely Windows;
                // a Windows program as its target only possibly (it may never have run).
                g.compatTool = tools.byAppId.value(g.storeId);
                if (!g.compatTool.isEmpty())
                    g.platform = isNativeTool(g.compatTool) ? Platform::Linux : Platform::Windows;
                else if (isWindowsProgram(exe))
                    g.platform = Platform::PossiblyWindows;
                else
                    g.platform = platformFromFolder(canonical) == Platform::Linux ? Platform::Linux : Platform::Unknown;
                if (g.platform == Platform::PossiblyWindows)
                    g.compatTool = tools.defaultTool;
                games.append(std::move(g));
            }
        }
    }
    return games;
}

} // namespace ssu
