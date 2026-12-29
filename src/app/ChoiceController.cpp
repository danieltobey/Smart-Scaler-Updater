#include "ChoiceController.h"
#include "PortalPaths.h"
#include "LibraryController.h"
#include "ChoiceApplier.h"
#include "LibraryRecords.h"
#include "LibraryStore.h"
#include "Log.h"
#include "PeVersion.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSaveFile>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// The files of a game that follow one selector.
QList<const LibraryFile *> selectorFiles(const ScannedGame &game, const QString &selector)
{
    QList<const LibraryFile *> files;
    for (const LibraryFile &f : game.libraries.files) {
        if (f.entry && f.entry->selector == selector)
            files.append(&f);
    }
    return files;
}

// The file whose version labels the selector: the highest-version lead file,
// as ChoiceApplier picks it.
const LibraryFile *leadFile(const QList<const LibraryFile *> &files)
{
    const LibraryFile *lead = nullptr;
    for (const LibraryFile *f : files) {
        if (f->entry->isLead() && (!lead || (f->version && (!lead->version || *f->version > *lead->version))))
            lead = f;
    }
    return lead ? lead : (files.isEmpty() ? nullptr : files.first());
}

QString rootOf(const ScannedGame &game)
{
    return game.libraries.root.isEmpty() ? game.game.folder : game.libraries.root;
}

} // namespace

ChoiceController::ChoiceController(const QString &dataFolder, LibraryRecords *records, HttpFactory http,
                                   QList<VendorSource> sources, QObject *parent)
    : QObject(parent), m_storeRoot(dataFolder + u"/libraries"_s), m_foldersPath(dataFolder + u"/game-folders.json"_s),
      m_records(records), m_http(http ? std::move(http) : HttpFactory(makeNetworkHttp)), m_sources(sources),
      m_choices(dataFolder + u"/game-choices.json"_s), m_originals(dataFolder + u"/originals"_s),
      m_versions(dataFolder + u"/vendor-versions.json"_s, std::move(sources))
{
    m_choices.load();
    m_originals.load();
    m_versions.load();
    loadFolders();
}

ChoiceController::~ChoiceController()
{
    {
        QMutexLocker lock(&m_mutex);
        m_queue.clear();
    }
    if (m_thread)
        m_thread->wait();
}

QList<SelectorRow> ChoiceController::rows(const ScannedGame &game) const
{
    LibraryStore store(m_storeRoot);
    store.load();
    const QList<StoredLibrary> stored = store.entries();
    const QString key = gameKey(game.game);
    QList<SelectorRow> rows;
    for (const QString &selector : Catalogue::selectors()) {
        const QList<const LibraryFile *> files = selectorFiles(game, selector);
        const LibraryFile *lead = leadFile(files);
        if (!lead)
            continue;
        const QString name = lead->entry->name;

        // The game's own version, its launch version (V6, Q7): the kept original,
        // else DLSS Updater's backup beside the file, else the file itself.
        // `untouched` is what the game holds without SSU's changes, which
        // Latest never goes below (ChoiceApplier): the kept original once SSU
        // changed the file, else the file as found.
        std::optional<Version> own = lead->version;
        std::optional<Version> untouched = lead->version;
        const QString livePath = rootOf(game) + u'/' + lead->relativePath;
        QString ownPath = livePath; // the original's file, for its build date (V2)
        if (const auto kept = m_originals.find(key, lead->relativePath)) {
            own = kept->absent ? std::nullopt : kept->version;
            ownPath = kept->absent ? QString() : m_originals.filePath(*kept);
            if (!kept->installedSha256.isEmpty())
                untouched = own;
        } else if (lead->original && lead->originalSource == u"DLSS Updater backup"_s) {
            own = lead->original;
            ownPath = livePath.chopped(4) + u".dlsss"_s; // "<name>.dll" -> "<name>.dlsss" (spec 03 L6)
        }
        const auto isStored = [&](const Version &v) {
            return std::ranges::any_of(stored, [&](const StoredLibrary &e) { return e.name == name && e.version == v; });
        };
        const auto annotate = [&](SelectorEntry &e) {
            if (!e.version)
                return;
            e.note = m_choices.note(key, selector, *e.version);
            e.rating = m_choices.rating(key, selector, *e.version);
        };

        SelectorRow row;
        row.selector = selector;

        // Latest: what applying it gives, never below the game's own version
        // (ChoiceApplier); an unknown version is never upgraded.
        SelectorEntry latest;
        latest.version = untouched;
        if (const auto newest = store.newest(name); newest && untouched && newest->version > *untouched)
            latest.version = newest->version;
        latest.downloaded = latest.version && isStored(*latest.version);
        annotate(latest);
        row.entries.append(latest);

        // Vendor releases from the launch version up (Q7), and stored versions
        // the lists don't have (no list fetched yet), newest first.
        QList<SelectorEntry> releases;
        const auto addRelease = [&](const Version &v, const QDate &date) {
            if (std::ranges::any_of(releases, [&](const SelectorEntry &e) { return e.version == v; }))
                return;
            SelectorEntry e;
            e.kind = SelectorEntry::Release;
            e.version = v;
            e.date = date;
            e.downloaded = isStored(v);
            e.original = own && v == *own;
            annotate(e);
            releases.append(e);
        };
        const QList<VendorRelease> listed = own ? m_versions.versionsFrom(name, *own) : m_versions.versions(name);
        for (const VendorRelease &r : listed)
            addRelease(r.version, r.date.toLocalTime().date());
        for (const StoredLibrary &e : stored) {
            if (e.name == name && (!own || e.version >= *own))
                addRelease(e.version, {});
        }
        // A locked version outside the list still shows as chosen.
        const VersionChoice choice = m_choices.choice(key, selector);
        if (choice.kind == VersionChoice::Specific)
            addRelease(choice.version, {});
        std::ranges::sort(releases, [](const SelectorEntry &a, const SelectorEntry &b) { return *a.version > *b.version; });
        row.entries += releases;

        // Original: merged into the release of the same version, else its own entry (V2).
        const bool merged = std::ranges::any_of(releases, [](const SelectorEntry &e) { return e.original; });
        if (!merged) {
            SelectorEntry original;
            original.kind = SelectorEntry::Original;
            original.version = own;
            original.original = true;
            original.downloaded = own && isStored(*own);
            if (const auto built = ownPath.isEmpty() ? std::nullopt : readPeBuildTime(ownPath))
                original.date = built->toLocalTime().date();
            annotate(original);
            row.entries.append(original);
        }

        // The saved choice.
        for (int i = 0; i < row.entries.size(); ++i) {
            const SelectorEntry &e = row.entries.at(i);
            const bool match = choice.kind == VersionChoice::Latest     ? e.kind == SelectorEntry::Latest
                               : choice.kind == VersionChoice::Original ? e.kind != SelectorEntry::Latest && e.original
                                                                        : e.kind == SelectorEntry::Release
                                                                              && e.version == choice.version;
            if (match) {
                row.current = i;
                break;
            }
        }

        {
            QMutexLocker lock(&m_mutex);
            const State state = m_state.value({key, selector});
            row.status = state.status;
            row.busy = state.busy;
        }
        if (row.status.isEmpty() && m_choices.isWaiting(key, selector))
            row.status = u"Waiting until %1 has finished updating the game"_s.arg(launcherName(game.game.launcher));
        rows.append(row);
    }
    return rows;
}

void ChoiceController::setState(const SelectorKey &key, const QString &status, bool busy, const QString &folder)
{
    {
        QMutexLocker lock(&m_mutex);
        if (status.isEmpty() && !busy)
            m_state.remove(key);
        else
            m_state.insert(key, {status, busy});
    }
    Q_EMIT rowsChanged(folder);
}

void ChoiceController::pick(const ScannedGame &game, const QString &selector, const VersionChoice &choice, bool hold)
{
    const QString key = gameKey(game.game);
    Job job;
    job.kind = Job::Pick;
    job.game = game;
    job.selector = selector;
    job.previous = m_choices.choice(key, selector);
    m_choices.setChoice(key, selector, choice);
    rememberFolder(game.game);
    {
        QMutexLocker lock(&m_mutex);
        // A newer pick for the same selector replaces one still queued.
        const auto same = [&](const Job &j) {
            return j.kind == Job::Pick && j.selector == selector && gameKey(j.game.game) == key;
        };
        if (const auto it = std::ranges::find_if(m_queue, same); it != m_queue.end()) {
            job.previous = it->previous;
            *it = job;
        } else {
            m_queue.append(job);
        }
    }
    setState({key, selector}, hold ? u"Queued until the current task has finished"_s : u"Applying…"_s, true,
             game.game.folder);
    if (!hold)
        runQueued();
}

void ChoiceController::setNote(const ScannedGame &game, const QString &selector, const Version &version,
                               const QString &note)
{
    m_choices.setNote(gameKey(game.game), selector, version, note);
    rememberFolder(game.game);
}

void ChoiceController::setRating(const ScannedGame &game, const QString &selector, const Version &version,
                                 Rating rating)
{
    m_choices.setRating(gameKey(game.game), selector, version, rating);
    rememberFolder(game.game);
}

int ChoiceController::gamesToRestore(const QList<ScannedGame> &games) const
{
    return int(std::ranges::count_if(games, [this](const ScannedGame &g) { return differsFromOriginals(m_originals, g); }));
}

void ChoiceController::restoreAll(const QList<ScannedGame> &games, bool hold)
{
    Job job;
    job.kind = Job::RestoreAll;
    job.games = games;
    {
        QMutexLocker lock(&m_mutex);
        m_queue.append(job);
    }
    if (!hold)
        runQueued();
}

QHash<QString, QSet<Version>> ChoiceController::versionsInUse(const QList<ScannedGame> &games)
{
    LibraryStore store(m_storeRoot);
    store.load();
    return ChoiceApplier(store, m_originals, m_choices, nullptr).versionsInUse(games);
}

bool ChoiceController::hasQueued() const
{
    QMutexLocker lock(&m_mutex);
    return !m_queue.isEmpty();
}

void ChoiceController::runQueued()
{
    if (m_thread || !hasQueued())
        return;
    m_thread = QThread::create([this] {
        for (;;) {
            Job job;
            {
                QMutexLocker lock(&m_mutex);
                if (m_queue.isEmpty())
                    return;
                job = m_queue.takeFirst();
            }
            runJob(job);
        }
    });
    m_thread->setObjectName(u"ssu-choices"_s);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread = nullptr;
        Q_EMIT finished();
    });
    Q_EMIT started();
    m_thread->start();
}

void ChoiceController::updateQueued(const QList<ScannedGame> &games)
{
    const auto fresh = [&](const ScannedGame &old) -> ScannedGame {
        const auto it = std::ranges::find_if(games, [&](const ScannedGame &g) { return g.game.folder == old.game.folder; });
        return it == games.end() ? old : *it;
    };
    QMutexLocker lock(&m_mutex);
    for (Job &job : m_queue) {
        if (job.kind == Job::Pick)
            job.game = fresh(job.game);
        else
            job.games = games;
    }
}

QString ChoiceController::fetch(const QList<MissingLibrary> &missing, LibraryStore &store, Http &http)
{
    // Picking is the permission to use the network (D13): list the releases
    // first if a wanted one isn't known yet.
    QSet<QString> unknown;
    for (const MissingLibrary &m : missing) {
        if (!m_versions.find(m.name, m.version))
            unknown.insert(m.name);
        for (const QString &f : m.followers)
            unknown.insert(f);
    }
    if (!unknown.isEmpty()) {
        Q_EMIT progress(listingVersionsText());
        m_versions.refresh(m_http, unknown);
    }
    const AuthenticodeVerifier verifier;
    for (const MissingLibrary &m : missing) {
        const QString what = describeLibrary(m.name, m.version);
        Q_EMIT progress(u"Downloading %1…"_s.arg(what));
        ProgressThrottle throttle;
        const QString error = fetchMissing({m}, m_versions, store, verifier, http, [&](qint64 received, qint64 total) {
            if (total > 0 && throttle.due(received, total))
                Q_EMIT progress(downloadProgressText(what, received, total));
        });
        if (!error.isEmpty())
            return error;
    }
    return {};
}

ScannedGame ChoiceController::rescan(const ScannedGame &game)
{
    const QList<ScannedGame> again = scanLibraries({game.game}, Catalogue::builtIn(), m_records);
    if (again.isEmpty())
        return game;
    ScannedGame fresh = again.first();
    fresh.libraries.antiCheatFiles = game.libraries.antiCheatFiles; // a file swap doesn't change them
    return fresh;
}

void ChoiceController::withApplier(LibraryRecords *records, const std::function<void(ChoiceApplier &)> &work)
{
    LibraryStore store(m_storeRoot);
    store.load();
    ChoiceApplier applier(store, m_originals, m_choices, records);
    applier.setVendorVersions(&m_versions);
    work(applier);
}

void ChoiceController::runJob(const Job &job)
{
    LibraryStore store(m_storeRoot);
    store.load();
    ChoiceApplier applier(store, m_originals, m_choices, m_records);
    applier.setVendorVersions(&m_versions);
    const std::unique_ptr<Http> http = m_http();

    if (job.kind == Job::RestoreAll) {
        Q_EMIT progress(u"Restoring original upscaler versions…"_s);
        QList<ScannedGame> changed;
        for (const ScannedGame &g : job.games) {
            if (differsFromOriginals(m_originals, g))
                changed.append(g);
        }
        applier.restoreAllOriginals(job.games);
        for (const ScannedGame &g : std::as_const(changed))
            Q_EMIT gameUpdated(rescan(g));
        for (const ScannedGame &g : job.games)
            Q_EMIT rowsChanged(g.game.folder);
        return;
    }

    const ScannedGame &game = job.game;
    const QString key = gameKey(game.game);
    const SelectorKey state{key, job.selector};
    setState(state, u"Applying…"_s, true, game.game.folder);
    Q_EMIT progress(u"Applying %1 to %2…"_s.arg(job.selector, game.game.name));

    ApplyResult result = applier.apply(game, job.selector);
    if (result.status == ApplyResult::NeedsDownload) {
        setState(state, u"Downloading…"_s, true, game.game.folder);
        const QString error = fetch(result.missing, store, *http);
        if (!error.isEmpty()) {
            result.status = ApplyResult::Failed;
            result.error = error;
        } else {
            Q_EMIT progress(u"Applying %1 to %2…"_s.arg(job.selector, game.game.name));
            result = applier.apply(game, job.selector);
            if (result.status == ApplyResult::NeedsDownload) {
                result.status = ApplyResult::Failed;
                result.error = u"the download didn't bring every file it needs"_s;
            }
        }
    }

    if (result.status == ApplyResult::Failed) {
        // V3: back to the previous choice, with an Important error saying why.
        m_choices.setChoice(key, job.selector, job.previous);
        {
            const LogScope scope(game.game.name, game.game.folder, LogScope::Important);
            qCCritical(lcLibraries).noquote()
                << u"Couldn't change %1: %2. The previous choice is kept"_s.arg(job.selector, result.error);
        }
        setState(state, u"Couldn't change it: %1"_s.arg(result.error), false, game.game.folder);
        // A failure part-way may have changed some files already.
        if (result.changed > 0)
            Q_EMIT gameUpdated(rescan(game));
        return;
    }
    setState(state, {}, false, game.game.folder);
    if (result.status == ApplyResult::Done && result.changed > 0)
        Q_EMIT gameUpdated(rescan(game));
}

void ChoiceController::afterScan(QList<ScannedGame> &games, LibraryRecords &records)
{
    LibraryStore store(m_storeRoot);
    store.load();
    ChoiceApplier applier(store, m_originals, m_choices, &records);
    applier.setVendorVersions(&m_versions);

    QSet<QString> present;
    QSet<int> changed;
    const QStringList withData = [&] {
        QStringList keys = m_choices.gameKeys() + m_originals.games();
        keys.removeDuplicates();
        return keys;
    }();
    for (int i = 0; i < games.size(); ++i) {
        const ScannedGame &g = games.at(i);
        const QString key = gameKey(g.game);
        present.insert(key);
        if (withData.contains(key))
            rememberFolder(g.game);
        if (g.game.installState != InstallState::Installed)
            continue;
        // V8: a game update's file becomes the original; the choice is applied again.
        if (!m_originals.forGame(key).isEmpty() && !applier.reapplyAfterGameUpdate(g).isEmpty())
            changed.insert(i);
    }

    // V3: choices that waited for the launcher, now that the game is idle.
    std::unique_ptr<Http> http;
    for (const auto &[key, selector] : m_choices.waiting()) {
        const auto it = std::ranges::find_if(games, [&](const ScannedGame &g) { return gameKey(g.game) == key; });
        if (it == games.end() || it->game.installState != InstallState::Installed)
            continue;
        const int index = int(it - games.begin());
        ApplyResult r = applier.apply(*it, selector);
        if (r.status == ApplyResult::NeedsDownload) {
            if (!http)
                http = m_http();
            const QString error = fetch(r.missing, store, *http);
            r = error.isEmpty() ? applier.apply(*it, selector) : ApplyResult{ApplyResult::Failed, {}, error, 0};
        }
        if (r.status == ApplyResult::Failed || r.status == ApplyResult::NeedsDownload) {
            // Stays waiting, so the next scan tries again.
            const LogScope scope(it->game.name, it->game.folder, LogScope::Important);
            qCCritical(lcLibraries).noquote()
                << u"Couldn't apply the %1 choice that waited for the update: %2"_s.arg(selector, r.error);
        } else if (r.status == ApplyResult::Done) {
            qCInfo(lcLibraries).noquote() << u"%1: %2 choice applied after the update"_s.arg(it->game.name, selector);
        }
        if (r.changed > 0)
            changed.insert(index);
    }

    // V9: a game's data goes when its launcher no longer lists it and its
    // folder is gone while the folder holding it is still there. A missing
    // drive or SD card (no parent folder either) keeps everything.
    bool foldersChanged = false;
    for (const QString &key : withData) {
        if (present.contains(key))
            continue;
        QString folder;
        {
            QMutexLocker lock(&m_mutex);
            folder = m_folders.value(key);
        }
        if (folder.isEmpty() && key.startsWith(u"folder:"_s))
            folder = key.sliced(7);
        if (folder.isEmpty())
            continue; // unknown: keep
        const QFileInfo info(folder);
        if (info.exists() || !QFileInfo(info.absolutePath()).isDir())
            continue;
        m_originals.release(key);
        m_choices.removeGame(key);
        {
            QMutexLocker lock(&m_mutex);
            m_folders.remove(key);
        }
        foldersChanged = true;
        qCInfo(lcLibraries).noquote() << u"%1 was uninstalled: its original upscaler files and choices are removed"_s.arg(
            QDir(folder).dirName());
    }
    if (foldersChanged)
        saveFolders();

    for (int i : std::as_const(changed)) {
        const QList<ScannedGame> again = scanLibraries({games.at(i).game}, Catalogue::builtIn(), &records);
        if (!again.isEmpty())
            games[i] = again.first();
    }
}

void ChoiceController::translatePortalPaths(const std::function<QString(const QString &)> &toHost)
{
    const QString prefix = u"folder:"_s;
    QStringList keys = m_choices.gameKeys() + m_originals.games();
    {
        QMutexLocker lock(&m_mutex);
        keys += m_folders.keys();
    }
    keys.removeDuplicates();
    bool foldersChanged = false;
    for (const QString &key : std::as_const(keys)) {
        if (!key.startsWith(prefix) || !isPortalPath(key.mid(prefix.size())))
            continue;
        const QString to = prefix + toHost(key.mid(prefix.size()));
        if (to == key)
            continue;
        m_choices.renameGame(key, to);
        m_originals.renameGame(key, to);
        QMutexLocker lock(&m_mutex);
        if (m_folders.contains(key) && !m_folders.contains(to))
            m_folders.insert(to, m_folders.take(key));
        foldersChanged = true;
        qCInfo(lcApp).noquote() << u"Moved the saved data of %1 to %2"_s.arg(key.mid(prefix.size()), to.mid(prefix.size()));
    }
    {
        QMutexLocker lock(&m_mutex);
        for (auto it = m_folders.begin(); it != m_folders.end(); ++it) {
            if (!isPortalPath(it.value()))
                continue;
            const QString host = toHost(it.value());
            foldersChanged = foldersChanged || host != it.value();
            it.value() = host;
        }
    }
    if (foldersChanged)
        saveFolders();
}

void ChoiceController::rememberFolder(const Game &game)
{
    const QString key = gameKey(game);
    {
        QMutexLocker lock(&m_mutex);
        if (m_folders.value(key) == game.folder)
            return;
        m_folders.insert(key, game.folder);
    }
    saveFolders();
}

void ChoiceController::loadFolders()
{
    QFile file(m_foldersPath);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
    QMutexLocker lock(&m_mutex);
    for (auto it = o.begin(); it != o.end(); ++it)
        m_folders.insert(it.key(), it.value().toString());
}

void ChoiceController::saveFolders() const
{
    QJsonObject o;
    {
        QMutexLocker lock(&m_mutex);
        for (auto it = m_folders.cbegin(); it != m_folders.cend(); ++it)
            o.insert(it.key(), it.value());
    }
    QDir().mkpath(QFileInfo(m_foldersPath).path());
    QSaveFile file(m_foldersPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(o).toJson()) < 0 || !file.commit())
        qCWarning(lcApp).noquote() << "Can't save" << m_foldersPath;
}

} // namespace ssu
