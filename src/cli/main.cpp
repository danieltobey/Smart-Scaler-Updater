// ssu-scan: runs game discovery and library detection (specs 02 and 03) and
// prints what it found. A stand-in for the Games table until the main window
// spec is built. Running it is the permission to read (spec 01 item 13).

#include "Catalogue.h"
#include "Discovery.h"
#include "DiscoveryWatcher.h"
#include "LibraryScanner.h"
#include "LibraryRecords.h"
#include "LibrarySources.h"
#include "LibraryStore.h"
#include "Scan.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QTextStream>

using namespace Qt::StringLiterals;
using namespace ssu;

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QString platformText(const Game &g)
{
    const QString name = platformName(g.platform);
    return g.compatTool.isEmpty() ? name : name + u", "_s + g.compatTool;
}

void print(const QList<ScannedGame> &rows, bool all, bool files)
{
    const QStringList columns = Catalogue::columns();
    int shown = 0;
    for (const ScannedGame &r : rows) {
        if (!all && r.libraries.isEmpty())
            continue;
        ++shown;
        const Game &g = r.game;
        const QString launchers = g.alsoIn.isEmpty() ? g.launcherLabel()
                                                      : g.launcherLabel() + u" ("_s + g.launchersText() + u')';
        out() << g.name << "  [" << launchers << " | " << platformText(g)
              << (g.installState != InstallState::Installed ? u" | "_s + installStateName(g.installState).toLower() : QString())
              << (r.libraries.changedByGameUpdate ? u" | changed by game update"_s : QString()) << "]\n";
        out() << "    " << g.folder << "\n";
        for (const QString &folder : r.libraries.folders()) {
            QStringList cells;
            for (const QString &c : columns) {
                const QString text = r.libraries.columnText(folder, c);
                if (text.isEmpty())
                    continue;
                const QString original = r.libraries.columnOriginal(folder, c);
                cells << u"%1 %2%3"_s.arg(c, text, original.isEmpty() ? QString() : u" ("_s + original + u')');
            }
            out() << "    /" << folder << ": " << (cells.isEmpty() ? u"(panel only)"_s : cells.join(u",  "_s)) << "\n";
        }
        if (files) {
            for (const LibraryFile &f : r.libraries.files) {
                const QString family = f.version ? f.entry->familyFor(*f.version) : QString();
                out() << "      " << f.relativePath << "  " << f.entry->brand << " " << f.entry->feature << "  "
                      << (f.version ? f.version->toString() : u"unknown ("_s + f.versionError + u')')
                      << (family.isEmpty() ? QString() : u"  ["_s + family + u']') << "\n";
            }
        }
    }
    out() << "\n" << shown << " of " << rows.size() << " games shown"
          << (all ? QString() : u" (those with an upscaler library; --all for every game)"_s) << "\n";
    out().flush();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(u"ssu"_s);

    QCommandLineParser parser;
    parser.setApplicationDescription(u"Lists installed games and their upscaler libraries."_s);
    parser.addHelpOption();
    const QCommandLineOption homeOpt(u"home"_s, u"Home folder to read launchers from."_s, u"dir"_s, QDir::homePath());
    const QCommandLineOption compatOpt(u"compat"_s, u"Compatibility mode: also search the default places."_s);
    const QCommandLineOption extraOpt(u"extra"_s, u"An extra game folder (repeatable)."_s, u"dir"_s);
    const QCommandLineOption allOpt(u"all"_s, u"Show all games, not only those with a library."_s);
    const QCommandLineOption filesOpt(u"files"_s, u"List every library file."_s);
    const QCommandLineOption storeOpt(u"store"_s, u"Library records file for change tracking."_s, u"file"_s);
    const QCommandLineOption watchOpt(u"watch"_s, u"Keep running and re-scan when launcher records change."_s);
    const QCommandLineOption watchSearchOpt(u"watch-searched"_s, u"With --watch, also watch searched folders."_s);
    const QCommandLineOption downloadOpt(
        u"download"_s, u"After the scan, download newer libraries the games use into this library store (spec 05)."_s,
        u"dir"_s);
    parser.addOptions({homeOpt, compatOpt, extraOpt, allOpt, filesOpt, storeOpt, watchOpt, watchSearchOpt, downloadOpt});
    parser.process(app);

    DiscoveryOptions options;
    options.home = parser.value(homeOpt);
    options.compatibilityMode = parser.isSet(compatOpt);
    options.extraFolders = parser.values(extraOpt);

    const Catalogue &catalogue = Catalogue::builtIn();
    LibraryRecords store(parser.value(storeOpt));
    const bool tracking = parser.isSet(storeOpt);
    if (tracking)
        store.load();

    Discovery discovery(options, catalogue);
    const bool all = parser.isSet(allOpt);
    const bool files = parser.isSet(filesOpt);

    auto scanAndPrint = [&](const QList<Game> &games) {
        QElapsedTimer timer;
        timer.start();
        const QList<ScannedGame> rows = scanLibraries(games, catalogue, tracking ? &store : nullptr);
        print(rows, all, files);
        out() << "Library scan: " << timer.elapsed() << " ms\n";
        out().flush();
    };

    QElapsedTimer timer;
    timer.start();
    const QList<Game> games = discovery.scan();
    out() << "Discovery: " << games.size() << " games in " << timer.elapsed() << " ms\n\n";
    if (parser.isSet(downloadOpt)) {
        const QList<ScannedGame> rows = scanLibraries(games, catalogue, tracking ? &store : nullptr);
        print(rows, all, files);
        LibraryStore libraries(parser.value(downloadOpt));
        libraries.load();
        const AuthenticodeVerifier verifier;
        LibraryDownloader downloader(libraries, verifier, makeNetworkHttp);
        timer.restart();
        qint64 shown = -1;
        const DownloadSummary s = downloader.run(oldestInGames(rows), {}, [&](qint64 received, qint64 total) {
            if (received / 10000000 == shown && received != total)
                return; // every 10 MB
            shown = received / 10000000;
            out() << "  " << received / 1000000 << " of " << total / 1000000 << " MB\n" << Qt::flush;
        });
        out() << "\nDownloaded " << s.downloaded.size() << " (" << s.downloaded.join(u", "_s) << "), "
              << s.failedChecks << " rejected, " << s.unreachable << " unreachable, " << s.requests
              << " API requests, " << timer.elapsed() << " ms\n";
        for (const StoredLibrary &e : libraries.entries())
            out() << "  " << e.name << " " << e.version.toString() << " " << e.repository << "@" << e.tag << " "
                  << e.sha << "\n";
        out().flush();
        return s.failedChecks || s.unreachable ? 1 : 0;
    }
    scanAndPrint(games);

    if (!parser.isSet(watchOpt))
        return 0;

    DiscoveryWatcher watcher;
    auto rearm = [&] {
        watcher.watchLaunchers(discovery.launcherWatchPaths());
    };
    rearm();
    if (parser.isSet(watchSearchOpt)) {
        QStringList places;
        for (const SearchPlace &p : discovery.searchPlaces())
            places << p.path;
        watcher.watchSearchPlaces(places);
    }
    QObject::connect(&watcher, &DiscoveryWatcher::launcherChanged, [&](Launcher l) {
        out() << "\n--- " << launcherName(l) << " records changed, re-reading it\n";
        scanAndPrint(discovery.rescanLauncher(l));
        rearm();
    });
    QObject::connect(&watcher, &DiscoveryWatcher::searchedFolderChanged, [&](const QString &folder) {
        out() << "\n--- " << folder << " changed, re-searching it\n";
        scanAndPrint(discovery.researchFolder(folder));
    });
    out() << "\nWatching " << watcher.watchedPaths().size() << " paths. Ctrl+C to stop.\n";
    out().flush();
    return app.exec();
}
