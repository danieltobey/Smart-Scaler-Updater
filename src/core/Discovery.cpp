#include "Discovery.h"
#include "LibraryScanner.h"
#include "Log.h"
#include "OtherReaders.h"
#include "SteamReader.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

bool contains(const QString &outer, const QString &inner)
{
    return outer == inner || inner.startsWith(outer + u'/');
}

// An extra game folder with a program at its top is one game (spec 03 L8).
bool isSingleGame(const SearchPlace &place)
{
    return place.extra && !QDir(place.path).entryList({u"*.exe"_s}, QDir::Files).isEmpty();
}

} // namespace

Discovery::Discovery(DiscoveryOptions options, const Catalogue &catalogue)
    : m_options(std::move(options)), m_catalogue(catalogue)
{
    m_readers.push_back(std::make_unique<SteamReader>(m_options.home));
    m_readers.push_back(std::make_unique<SteamShortcutReader>(m_options.home));
    m_readers.push_back(std::make_unique<HeroicReader>(m_options.home));
    m_readers.push_back(std::make_unique<LutrisReader>(m_options.home));
    m_readers.push_back(std::make_unique<BottlesReader>(m_options.home));
    m_readers.push_back(std::make_unique<FaugusReader>(m_options.home));
}

Discovery::~Discovery() = default;

QList<Game> Discovery::scan()
{
    for (auto &reader : m_readers)
        readLauncher(*reader);
    updatePlaces();
    m_searched.clear();
    for (const SearchPlace &place : std::as_const(m_places))
        searchPlace(place);
    merge();
    return m_merged;
}

QList<Game> Discovery::rescanLauncher(Launcher launcher)
{
    for (auto &reader : m_readers) {
        if (reader->launcher() == launcher)
            readLauncher(*reader);
    }
    // Steam's libraries and Heroic's install folder are search places.
    if (launcher == Launcher::Steam || launcher == Launcher::Heroic)
        updatePlaces();
    merge();
    return m_merged;
}

QList<Game> Discovery::researchFolder(const QString &folder)
{
    const QString canonical = QFileInfo(folder).canonicalFilePath();
    const QString path = canonical.isEmpty() ? QDir::cleanPath(folder) : canonical;
    for (const SearchPlace &place : std::as_const(m_places)) {
        if (!contains(place.path, path))
            continue;
        if (path == place.path || isSingleGame(place)) {
            // The place's own list changed, or it is one game: search it again.
            m_searched.removeIf([&](const auto &it) { return contains(place.path, it.key()); });
            searchPlace(place);
        } else {
            // Only the folder directly under the place that holds the change.
            const QString first = path.sliced(place.path.size() + 1).section(u'/', 0, 0);
            searchCandidate(place.path + u'/' + first);
        }
        break;
    }
    merge();
    return m_merged;
}

QHash<Launcher, QStringList> Discovery::launcherWatchPaths() const
{
    QHash<Launcher, QStringList> out;
    for (const auto &reader : m_readers)
        out[reader->launcher()] += reader->watchPaths();
    return out;
}

void Discovery::readLauncher(LauncherReader &reader)
{
    m_byLauncher.insert(reader.launcher(), reader.read());
}

void Discovery::updatePlaces()
{
    QStringList defaults;
    if (m_options.compatibilityMode) {
        for (const auto &reader : m_readers) {
            if (auto *steam = dynamic_cast<SteamReader *>(reader.get()))
                defaults += steam->commonFolders();
            if (auto *heroic = dynamic_cast<HeroicReader *>(reader.get()))
                defaults += heroic->installFolders();
        }
        defaults << QDir(m_options.home).filePath(u"Games"_s);
    }
    QList<SearchPlace> places;
    QSet<QString> seen;
    auto add = [&](const QString &path, bool extra) {
        const QString canonical = QFileInfo(path).canonicalFilePath();
        if (canonical.isEmpty() || !QFileInfo(canonical).isDir()) {
            if (extra)
                qCWarning(lcDiscovery).noquote() << "Extra game folder missing:" << path;
            return;
        }
        if (seen.contains(canonical))
            return;
        seen.insert(canonical);
        places.append({canonical, extra});
    };
    for (const QString &p : std::as_const(m_options.extraFolders))
        add(p, true);
    for (const QString &p : std::as_const(defaults))
        add(p, false);
    m_places = places;
}

void Discovery::searchPlace(const SearchPlace &place)
{
    if (isSingleGame(place)) {
        searchCandidate(place.path);
        return;
    }
    const QDir dir(place.path);
    for (const QString &sub : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        searchCandidate(dir.filePath(sub));
}

void Discovery::searchCandidate(const QString &folder)
{
    const QString canonical = QFileInfo(folder).canonicalFilePath();
    const QString key = canonical.isEmpty() ? QDir::cleanPath(folder) : canonical;
    m_searched.remove(key);
    if (canonical.isEmpty() || !LibraryScanner::containsLibrary(canonical, m_catalogue))
        return;
    Game g;
    g.launcher = Launcher::FolderSearch;
    g.name = QFileInfo(canonical).fileName();
    g.folder = canonical;
    g.platform = Platform::PossiblyWindows; // it holds Windows upscaler libraries
    m_searched.insert(canonical, g);
}

void Discovery::merge()
{
    QList<Game> launcherGames;
    QList<Game> linked;
    for (const auto &reader : m_readers) {
        for (const Game &g : m_byLauncher.value(reader->launcher())) {
            if (!g.linkedSteamAppId.isEmpty())
                linked.append(g);
            else
                launcherGames.append(g);
        }
    }
    // The launcher that installs the game owns it (G3): Steam first, Lutris last.
    std::ranges::stable_sort(launcherGames, {}, [](const Game &g) { return int(g.launcher); });

    QList<Game> merged;
    QHash<QString, qsizetype> byFolder;
    for (const Game &g : std::as_const(launcherGames)) {
        const auto it = byFolder.constFind(g.folder);
        if (it == byFolder.cend()) {
            byFolder.insert(g.folder, merged.size());
            merged.append(g);
            continue;
        }
        Game &owner = merged[*it];
        if (owner.launcher == g.launcher)
            owner.sharedStoreIds.append(g.storeId);
        else if (!owner.alsoIn.contains(g.launcher))
            owner.alsoIn.append(g.launcher);
    }
    for (const Game &g : std::as_const(linked)) {
        const auto owner = std::ranges::find_if(merged, [&](const Game &m) {
            return m.launcher == Launcher::Steam
                && (m.storeId == g.linkedSteamAppId || m.sharedStoreIds.contains(g.linkedSteamAppId));
        });
        if (owner == merged.end()) {
            qCInfo(lcDiscovery).noquote() << launcherName(g.launcher) << ":" << g.name
                                          << "runs through Steam, which doesn't have it installed; skipped";
            continue;
        }
        if (!owner->alsoIn.contains(g.launcher))
            owner->alsoIn.append(g.launcher);
    }
    // Found by searching: merged into a launcher's game when one holds the other.
    for (const Game &g : std::as_const(m_searched)) {
        const bool known = std::ranges::any_of(merged, [&](const Game &m) {
            return m.launcher != Launcher::FolderSearch && (contains(m.folder, g.folder) || contains(g.folder, m.folder));
        });
        if (!known)
            merged.append(g);
    }
    std::ranges::sort(merged, [](const Game &a, const Game &b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });

    // Log additions and removals (spec 02 item 10).
    QSet<QString> before;
    for (const Game &g : std::as_const(m_merged))
        before.insert(g.folder);
    QSet<QString> after;
    for (const Game &g : std::as_const(merged)) {
        after.insert(g.folder);
        if (m_hasMerged && !before.contains(g.folder))
            qCInfo(lcDiscovery).noquote() << "New game:" << g.name << "(" << g.launchersText() << ")";
    }
    for (const Game &g : std::as_const(m_merged)) {
        if (!after.contains(g.folder))
            qCInfo(lcDiscovery).noquote() << "Game removed:" << g.name << "(" << g.launchersText() << ")";
    }
    m_merged = merged;
    m_hasMerged = true;
}

} // namespace ssu
