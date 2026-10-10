#include "AntiCheat.h"
#include "Log.h"

#include <QDirIterator>
#include <algorithm>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

const QString kEasyAntiCheat = u"Easy Anti-Cheat"_s;
const QString kBattlEye = u"BattlEye"_s;
const QString kGameGuard = u"nProtect GameGuard"_s;
const QString kGeneric = u"anti-cheat"_s;

// Folder levels below the game folder whose entries are looked at: markers
// such as <game>/<project>/Binaries/Win64/BattlEye/ are found, nothing deeper.
constexpr int kMaxDepth = 3;
// Folders listed at most per game, so a game made of loose files stays fast.
constexpr int kMaxFolders = 4000;

// The anti-cheat an entry's name shows, or an empty string.
QString markerFor(const QString &name, bool isDir)
{
    if (isDir) {
        if (name.compare(u"EasyAntiCheat", Qt::CaseInsensitive) == 0)
            return kEasyAntiCheat;
        if (name.compare(u"BattlEye", Qt::CaseInsensitive) == 0)
            return kBattlEye;
        if (name.compare(u"GameGuard", Qt::CaseInsensitive) == 0)
            return kGameGuard;
    }
    if (name.startsWith(u"EasyAntiCheat_EOS", Qt::CaseInsensitive))
        return kEasyAntiCheat;
    if (name.startsWith(u"BEService", Qt::CaseInsensitive))
        return kBattlEye;
    if (isDir)
        return {};
    // Easy Anti-Cheat's launcher, which starts the game with it.
    if (name.compare(u"start_protected_game.exe", Qt::CaseInsensitive) == 0)
        return kEasyAntiCheat;
    if (name.endsWith(u".exe", Qt::CaseInsensitive) && name.contains(u"AntiCheat", Qt::CaseInsensitive))
        return name.contains(u"EasyAntiCheat", Qt::CaseInsensitive) ? kEasyAntiCheat : kGeneric;
    return {};
}

void addUnique(QStringList &list, const QStringList &more)
{
    for (const QString &s : more)
        if (!list.contains(s))
            list << s;
}

} // namespace

QStringList findAntiCheatFiles(const QString &gameFolder)
{
    QStringList found;
    if (gameFolder.isEmpty())
        return found;
    // Breadth first, one folder at a time, never through symbolic links.
    QList<std::pair<QString, int>> queue{{gameFolder, 0}};
    int listed = 0;
    for (qsizetype i = 0; i < queue.size() && listed < kMaxFolders; ++i) {
        const auto [folder, depth] = queue.at(i);
        ++listed;
        QDirIterator it(folder, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        while (it.hasNext()) {
            it.next();
            const QFileInfo info = it.fileInfo();
            const bool isDir = info.isDir() && !info.isSymLink();
            const QString marker = markerFor(info.fileName(), info.isDir());
            if (!marker.isEmpty()) {
                if (!found.contains(marker))
                    found << marker;
                continue; // nothing more to learn inside an anti-cheat's own folder
            }
            if (isDir && depth < kMaxDepth)
                queue.append({info.filePath(), depth + 1});
        }
    }
    if (found.size() > 1)
        found.removeAll(kGeneric); // the specific name says more
    found.sort(Qt::CaseInsensitive);
    return found;
}

AntiCheatList AntiCheatList::builtIn()
{
    QFile file(u":/ssu/anticheat.json"_s);
    if (file.open(QIODevice::ReadOnly)) {
        if (auto list = fromJson(file.readAll()))
            return *std::move(list);
    }
    qCWarning(lcLibraries) << "The built-in anti-cheat list can't be read";
    return {};
}

bool isIgnoredAntiCheat(const QString &name)
{
    static const QStringList ignored{u"VAC"_s, u"Valve Anti-Cheat"_s, u"FairFight"_s, u"PunkBuster"_s};
    return std::ranges::any_of(ignored, [&](const QString &i) { return name.compare(i, Qt::CaseInsensitive) == 0; });
}

std::optional<AntiCheatList> AntiCheatList::fromJson(const QByteArray &json)
{
    // AreWeAntiCheatYet's games.json is a list of games; the shipped copy is
    // an object with the list under "games" and a note on where it came from.
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    const QJsonArray games = doc.isArray() ? doc.array() : doc.object().value("games"_L1).toArray();
    AntiCheatList list;
    bool anyGame = false;
    for (const QJsonValue &v : games) {
        const QJsonObject game = v.toObject();
        const QString name = game.value("name"_L1).toString().trimmed();
        const QJsonValue anticheats = game.value("anticheats"_L1);
        if (name.isEmpty() || !anticheats.isArray())
            continue;
        anyGame = true;
        QStringList names;
        for (const QJsonValue &a : anticheats.toArray()) {
            const QString s = a.toString().trimmed();
            if (!s.isEmpty() && !names.contains(s) && !isIgnoredAntiCheat(s))
                names << s;
        }
        if (names.isEmpty())
            continue; // listed, but no anti-cheat: doesn't count
        ++list.m_count;
        // "storeIds": {"steam": "976730"} in AreWeAntiCheatYet's file, "steam" in the trimmed one.
        QJsonValue steam = game.value("steam"_L1);
        if (steam.isUndefined())
            steam = game.value("storeIds"_L1).toObject().value("steam"_L1);
        const QString steamId = steam.isDouble() ? QString::number(qint64(steam.toDouble())) : steam.toString().trimmed();
        if (!steamId.isEmpty())
            addUnique(list.m_bySteamId[steamId], names);
        addUnique(list.m_byName[name.toLower()], names);
    }
    if (!anyGame)
        return std::nullopt;
    return list;
}

QString AntiCheatList::downloadedPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/anticheat.json"_s;
}

AntiCheatList AntiCheatList::load(const QString &downloaded)
{
    if (!downloaded.isEmpty() && QFileInfo::exists(downloaded)) {
        QFile file(downloaded);
        if (file.open(QIODevice::ReadOnly)) {
            if (auto list = fromJson(file.readAll()))
                return *std::move(list);
        }
        qCWarning(lcLibraries).noquote() << "The downloaded anti-cheat list" << downloaded
                                         << "can't be read; using the built-in one";
    }
    return builtIn();
}

QStringList AntiCheatList::antiCheats(const Game &game) const
{
    // Steam games by app ID only: names differ too often between stores and
    // editions. Other stores' games by their exact name, ignoring case.
    if (game.launcher == Launcher::Steam)
        return game.storeId.isEmpty() ? QStringList{} : m_bySteamId.value(game.storeId);
    const QString name = game.name.trimmed().toLower();
    return name.isEmpty() ? QStringList{} : m_byName.value(name);
}

} // namespace ssu
