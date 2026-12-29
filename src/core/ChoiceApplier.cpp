#include "ChoiceApplier.h"
#include "GameWriter.h"
#include "LibraryRecords.h"
#include "LibraryStore.h"
#include "Log.h"
#include "Originals.h"
#include "Scan.h"
#include "PeVersion.h"
#include "VendorVersions.h"

#include <QFileInfo>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// LibraryFile::originalSource of a DLSS Updater backup (spec 03 L6).
const QString DlssUpdaterSource = u"DLSS Updater backup"_s;

QString rootOf(const ScannedGame &game)
{
    return game.libraries.root.isEmpty() ? game.game.folder : game.libraries.root;
}

// What to do with one file.
struct Step {
    const LibraryFile *file = nullptr;
    std::optional<StoredLibrary> install; // empty: put back the original
};

// Every file of one selector and what its choice does with it (V3).
struct Plan {
    QList<Step> steps;
    QList<MissingLibrary> missing; // non-empty: nothing may change until fetched
};

std::optional<StoredLibrary> stored(const LibraryStore &store, const QString &name, const Version &version)
{
    for (const StoredLibrary &e : store.entries()) {
        if (e.name == name && e.version == version)
            return e;
    }
    return std::nullopt;
}

std::optional<StoredLibrary> storedFromRelease(const LibraryStore &store, const QString &name, const QString &tag)
{
    for (const StoredLibrary &e : store.entries()) {
        if (e.name == name && e.tag == tag)
            return e;
    }
    return std::nullopt;
}

QString fileName(const LibraryFile &f)
{
    return f.entry ? f.entry->name : QFileInfo(f.relativePath).fileName().toLower();
}

qint64 modifiedMs(const QString &path)
{
    return QFileInfo(path).lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
}

// One file's change for the log and the task's results (spec 07 U10):
// "nvngx_dlss.dll 310.2.0 → 310.9.1"; `name` is the file name or its path.
QString changeText(const QString &name, const LibraryFile &f, const QString &to)
{
    QString from = f.shortVersion();
    if (f.developmentBuild)
        from += u" (development build)"_s;
    return u"%1 %2 → %3"_s.arg(name, from, to);
}

QString installText(const QString &name, const Step &step)
{
    return changeText(name, *step.file, step.file->entry->shortVersion(step.install->version));
}

QString restoreText(const QString &name, const Step &step, const std::optional<KeptOriginal> &kept)
{
    if (kept && kept->absent)
        return changeText(name, *step.file, u"removed (SSU added it)"_s);
    const std::optional<Version> version = kept ? kept->version : step.file->original;
    return changeText(name, *step.file,
                      (version ? step.file->entry->shortVersion(*version) : u"unknown"_s) + u" (original)"_s);
}

// With `indexOnly`, nothing is read but the scan, the kept originals' index
// and the store's index (wouldChange, on the GUI thread).
Plan makePlan(const LibraryStore &store, const Originals &originals, const VendorVersions *versions,
              const ScannedGame &game, const QString &selector, const VersionChoice &choice, bool indexOnly = false)
{
    Plan result;
    const QString key = gameKey(game.game);
    QHash<QString, QList<const LibraryFile *>> byFolder;
    for (const LibraryFile &f : game.libraries.files) {
        if (f.entry && f.entry->selector == selector)
            byFolder[f.folder()].append(&f);
    }
    for (auto it = byFolder.cbegin(); it != byFolder.cend(); ++it) {
        QList<const LibraryFile *> folderFiles = it.value();
        // The lead whose version labels the selector: the highest-version lead
        // file; every other file of the selector follows its release (V1).
        const LibraryFile *lead = nullptr;
        for (const LibraryFile *f : std::as_const(folderFiles)) {
            if (f->entry->isLead() && (!lead || (f->version && (!lead->version || *f->version > *lead->version))))
                lead = f;
        }
        if (!lead)
            lead = folderFiles.first();

        // What the game holds without SSU's changes: the kept original, else
        // the file itself (SSU never changed it). Latest never goes below it.
        const auto originalVersion = [&](const LibraryFile *f) -> std::optional<Version> {
            if (const auto kept = originals.find(key, f->relativePath))
                return kept->absent ? std::nullopt : kept->version;
            return f->version;
        };
        // Whether that is an NVIDIA development build (spec 07 U7).
        const auto originalIsDevelopment = [&](const LibraryFile *f) {
            const auto kept = originals.find(key, f->relativePath);
            if (!kept)
                return f->developmentBuild;
            if (kept->absent || f->entry->brand != "DLSS"_L1)
                return false;
            if (!indexOnly)
                return isDevelopmentBuildFile(originals.filePath(*kept));
            // From the index: SSU put a file of the original's own version in
            // its place, which Latest does only for a development build.
            return !kept->installedSha256.isEmpty() && f->version == kept->version && !f->developmentBuild;
        };
        // Latest's target: the newest stored version above the game's own. A
        // development build counts as older than the release of its own
        // version (spec 07 U7); an unknown version is never upgraded (spec 03 L3).
        const auto latest = [&](const LibraryFile *f) -> std::optional<StoredLibrary> {
            const auto newest = store.newest(fileName(*f));
            const auto own = originalVersion(f);
            if (!newest || !own)
                return std::nullopt;
            if (newest->version > *own || (newest->version == *own && originalIsDevelopment(f)))
                return newest;
            return std::nullopt;
        };
        // The game's launch version, which Original puts back (V6): as above,
        // but DLSS Updater's backup beside a file SSU never changed.
        const auto launchVersion = [&](const LibraryFile *f) -> std::optional<Version> {
            if (!originals.find(key, f->relativePath) && f->original && f->originalSource == DlssUpdaterSource)
                return f->original;
            return originalVersion(f);
        };

        std::optional<StoredLibrary> leadTarget;
        switch (choice.kind) {
        case VersionChoice::Original:
            break;
        case VersionChoice::Latest:
            leadTarget = latest(lead);
            break;
        case VersionChoice::Specific:
            leadTarget = stored(store, fileName(*lead), choice.version);
            break;
        }
        // Latest with nothing newer stored means the game's own file: put back
        // only what SSU changed. A file SSU never changed stays as it is, even
        // when another tool (DLSS Updater) replaced it: that is the game's
        // file as far as Latest goes, never a reason to go below it.
        const auto leaveAlone = [&](const LibraryFile *f, const std::optional<StoredLibrary> &target) {
            return choice.kind == VersionChoice::Latest && !target && !originals.find(key, f->relativePath);
        };
        if (!leaveAlone(lead, leadTarget))
            result.steps.append({lead, leadTarget});
        MissingLibrary missing{fileName(*lead), choice.version, {}};
        bool leadMissing = choice.kind == VersionChoice::Specific && !leadTarget
                           && launchVersion(lead) != choice.version;

        for (const LibraryFile *f : std::as_const(folderFiles)) {
            if (f == lead)
                continue;
            std::optional<StoredLibrary> target;
            if (leadTarget) {
                target = storedFromRelease(store, fileName(*f), leadTarget->tag);
                if (!target && versions) {
                    if (const auto leadRelease = versions->find(fileName(*lead), leadTarget->version)) {
                        if (const auto alongside = versions->releaseAlongside(fileName(*f), *leadRelease))
                            target = stored(store, fileName(*f), alongside->version);
                    }
                }
                if (!target && choice.kind == VersionChoice::Latest) {
                    // Not in the lead's release: its own newest, if newer than the game's.
                    target = latest(f);
                } else if (!target) {
                    missing.followers.append(fileName(*f));
                }
            } else if (leadMissing) {
                missing.followers.append(fileName(*f));
            }
            if (!leaveAlone(f, target))
                result.steps.append({f, target});
        }
        if (leadMissing || !missing.followers.isEmpty()) {
            missing.followers.removeDuplicates();
            if (!result.missing.contains(missing))
                result.missing.append(missing);
        }
    }
    return result;
}

} // namespace

ChoiceApplier::ChoiceApplier(LibraryStore &store, Originals &originals, GameChoices &choices, LibraryRecords *records)
    : m_store(store), m_originals(originals), m_choices(choices), m_records(records)
{
}

ApplyResult ChoiceApplier::apply(const ScannedGame &game, const QString &selector)
{
    ApplyResult result;
    const QString key = gameKey(game.game);
    const QString root = rootOf(game);
    const bool has = std::ranges::any_of(game.libraries.files, [&](const LibraryFile &f) {
        return f.entry && f.entry->selector == selector;
    });
    if (!has)
        return result;
    const LogScope scope(game.game.name, game.game.folder);

    // Never while the launcher works on the game (spec 01 item 8, V3).
    if (game.game.installState != InstallState::Installed) {
        m_choices.setWaiting(key, selector, true);
        qCInfo(lcLibraries).noquote() << u"%1 choice saved; it will be applied once %2 has finished updating"_s.arg(
            selector, game.game.name);
        result.status = ApplyResult::Waiting;
        return result;
    }

    // Plan every file first, so a missing download changes nothing (V3).
    const Plan plan = makePlan(m_store, m_originals, m_versions, game, selector, m_choices.choice(key, selector));
    if (!plan.missing.isEmpty()) {
        result.status = ApplyResult::NeedsDownload;
        result.missing = plan.missing;
        return result;
    }

    GameWriter writer(m_originals);
    for (const Step &step : std::as_const(plan.steps)) {
        const QString path = root + u'/' + step.file->relativePath;
        const QString name = QFileInfo(step.file->relativePath).fileName();
        QString error;
        if (step.install) {
            const QString source = m_store.filePath(*step.install);
            if (QFileInfo(path).isFile() && QFileInfo(path).size() == step.install->size
                && fileSha256(path) == fileSha256(source))
                continue; // already there
            if (!writer.install(key, root, step.file->relativePath, source, &error)) {
                const LogScope important(LogScope::Important);
                qCWarning(lcLibraries).noquote()
                    << u"Couldn't put %1 %2 into %3: %4"_s.arg(step.file->entry->brand, step.install->version.toString(),
                                                              step.file->relativePath, error);
                result.status = ApplyResult::Failed;
                result.error = error;
                return result;
            }
            if (m_records)
                m_records->recordWrite(path, QFileInfo(path).size(), modifiedMs(path), step.install->version, true);
            result.changes.append(installText(name, step));
            qCInfo(lcLibraries).noquote() << installText(step.file->relativePath, step);
        } else {
            auto kept = m_originals.find(key, step.file->relativePath);
            if (!kept && step.file->originalSource == DlssUpdaterSource) {
                // DLSS Updater replaced the game's file and left the game's own
                // beside it: that is the original (V6), kept before it's put back.
                if (!m_originals.keep(key, root, step.file->relativePath, &error)) {
                    const LogScope important(LogScope::Important);
                    qCWarning(lcLibraries).noquote()
                        << u"Couldn't keep the original %1: %2"_s.arg(step.file->relativePath, error);
                    result.status = ApplyResult::Failed;
                    result.error = error;
                    return result;
                }
                kept = m_originals.find(key, step.file->relativePath);
            }
            // Put back only when the game's file isn't its original already.
            const bool differs = kept && (kept->absent ? QFileInfo::exists(path) : fileSha256(path) != kept->sha256);
            if (!differs)
                continue;
            if (!writer.restore(key, root, step.file->relativePath, &error)) {
                const LogScope important(LogScope::Important);
                qCWarning(lcLibraries).noquote()
                    << u"Couldn't put back the original %1: %2"_s.arg(step.file->relativePath, error);
                result.status = ApplyResult::Failed;
                result.error = error;
                return result;
            }
            if (m_records && !kept->absent)
                m_records->recordWrite(path, QFileInfo(path).size(), modifiedMs(path), kept->version, false);
            result.changes.append(restoreText(name, step, kept));
            qCInfo(lcLibraries).noquote() << restoreText(step.file->relativePath, step, kept);
        }
        ++result.changed;
    }
    m_choices.setWaiting(key, selector, false);
    return result;
}

QStringList ChoiceApplier::wouldChange(const ScannedGame &game, const QString &selector) const
{
    const QString key = gameKey(game.game);
    const Plan plan =
        makePlan(m_store, m_originals, m_versions, game, selector, m_choices.choice(key, selector), true);
    if (!plan.missing.isEmpty())
        return {};
    // By the scanned versions and sizes only: no file is read.
    QStringList changes;
    for (const Step &step : plan.steps) {
        const LibraryFile &f = *step.file;
        const QString name = QFileInfo(f.relativePath).fileName();
        if (step.install) {
            if (!f.version || *f.version != step.install->version || f.developmentBuild || f.size != step.install->size)
                changes.append(installText(name, step));
            continue;
        }
        const auto kept = m_originals.find(key, f.relativePath);
        bool change = false;
        if (kept)
            change = kept->absent || f.version != kept->version || f.size != kept->size;
        else if (f.originalSource == DlssUpdaterSource)
            change = f.original && f.original != f.version;
        if (change)
            changes.append(restoreText(name, step, kept));
    }
    return changes;
}

ApplyResult ChoiceApplier::applyAll(const ScannedGame &game)
{
    ApplyResult all;
    for (const QString &selector : Catalogue::selectors()) {
        const ApplyResult r = apply(game, selector);
        all.changed += r.changed;
        all.missing += r.missing;
        if (r.status > all.status) {
            all.status = r.status;
            if (!r.error.isEmpty())
                all.error = r.error;
        }
    }
    return all;
}

QStringList ChoiceApplier::reapplyAfterGameUpdate(const ScannedGame &game)
{
    const QString key = gameKey(game.game);
    const QString root = rootOf(game);
    QSet<QString> selectors;
    bool putBack = false;
    const LogScope scope(game.game.name, game.game.folder);
    for (const KeptOriginal &kept : m_originals.forGame(key)) {
        const QFileInfo info(root + u'/' + kept.relativePath);
        const qint64 size = info.isFile() ? info.size() : -1;
        const qint64 modified = info.isFile() ? modifiedMs(info.filePath()) : 0;
        if (!m_originals.changedByOthers(key, kept.relativePath, size, modified))
            continue;
        // V8a: SSU had changed this file, and something put the original
        // back (a launcher's file check): byte for byte, or removed again
        // where SSU had added it.
        const bool back = !kept.installedSha256.isEmpty()
            && (kept.absent ? size < 0 : size == kept.size && fileSha256(info.filePath()) == kept.sha256);
        putBack = putBack || back;
        QString error;
        if (!m_originals.replace(key, root, kept.relativePath, &error)) {
            const LogScope important(LogScope::Important);
            qCWarning(lcLibraries).noquote() << u"Couldn't keep the updated %1: %2"_s.arg(kept.relativePath, error);
            continue;
        }
        if (back)
            qCInfo(lcLibraries).noquote() << u"%1 put back to the game's own file by something else"_s.arg(kept.relativePath);
        else
            qCInfo(lcLibraries).noquote() << u"%1 changed by a game update; it is now the original"_s.arg(kept.relativePath);
        for (const LibraryFile &f : game.libraries.files) {
            if (f.relativePath == kept.relativePath && f.entry && !f.entry->selector.isEmpty())
                selectors.insert(f.entry->selector);
        }
    }
    if (putBack) {
        // V8a: re-applying would be undone at the launcher's next start, so
        // the whole game goes to Original (which also puts back any other
        // file SSU changed).
        for (const LibraryFile &f : game.libraries.files) {
            if (f.entry && !f.entry->selector.isEmpty())
                selectors.insert(f.entry->selector);
        }
        for (const QString &selector : std::as_const(selectors))
            m_choices.setChoice(key, selector, VersionChoice::original());
        m_choices.setFilesPutBack(key, true);
        const LogScope important(LogScope::Important);
        qCWarning(lcLibraries).noquote()
            << u"Left on Original: its launcher or a file check put the game's own upscaler files back, so an "
               "upgrade wouldn't last. Pick Latest in the game's panel to try again"_s;
    }
    QStringList reapplied;
    for (const QString &selector : Catalogue::selectors()) {
        if (!selectors.contains(selector))
            continue;
        apply(game, selector); // silent: logged only (spec 01 item 9)
        reapplied.append(selector);
    }
    return reapplied;
}

int ChoiceApplier::restoreAllOriginals(const QList<ScannedGame> &games)
{
    int changedGames = 0;
    for (const ScannedGame &game : games) {
        const QString key = gameKey(game.game);
        int changed = 0;
        for (const QString &selector : Catalogue::selectors()) {
            const bool has = std::ranges::any_of(game.libraries.files, [&](const LibraryFile &f) {
                return f.entry && f.entry->selector == selector;
            });
            if (!has)
                continue;
            m_choices.setChoice(key, selector, VersionChoice::original());
            const ApplyResult r = apply(game, selector);
            changed += r.changed + (r.status == ApplyResult::Waiting ? 1 : 0);
        }
        if (changed > 0)
            ++changedGames;
    }
    qCInfo(lcLibraries).noquote() << u"Original upscaler versions restored in %1 games"_s.arg(changedGames);
    return changedGames;
}

QHash<QString, QSet<Version>> ChoiceApplier::versionsInUse(const QList<ScannedGame> &games) const
{
    QHash<QString, QSet<Version>> inUse;
    QSet<QString> keptReleases; // (name, tag) of locked lead files' releases
    const QList<StoredLibrary> entries = m_store.entries();
    for (const ScannedGame &game : games) {
        const QString key = gameKey(game.game);
        for (const LibraryFile &f : game.libraries.files) {
            if (!f.entry)
                continue;
            if (f.version)
                inUse[f.entry->name].insert(*f.version);
            if (f.entry->selector.isEmpty())
                continue;
            const VersionChoice choice = m_choices.choice(key, f.entry->selector);
            if (choice.kind != VersionChoice::Specific || !f.entry->isLead())
                continue;
            inUse[f.entry->name].insert(choice.version);
            for (const StoredLibrary &e : entries) {
                if (e.name == f.entry->name && e.version == choice.version)
                    keptReleases.insert(e.tag);
            }
        }
    }
    // Files following a locked lead come from the same release.
    for (const StoredLibrary &e : entries) {
        if (keptReleases.contains(e.tag))
            inUse[e.name].insert(e.version);
    }
    return inUse;
}

bool differsFromOriginals(const Originals &originals, const ScannedGame &game)
{
    const QString key = gameKey(game.game);
    for (const KeptOriginal &kept : originals.forGame(key)) {
        const bool present = std::ranges::any_of(game.libraries.files, [&](const LibraryFile &f) {
            return f.relativePath == kept.relativePath;
        });
        if (!kept.installedSha256.isEmpty() || (kept.absent && present))
            return true;
    }
    return std::ranges::any_of(game.libraries.files, [&](const LibraryFile &f) {
        return f.entry && !f.entry->selector.isEmpty() && f.originalSource == DlssUpdaterSource && f.original
               && f.original != f.version && !originals.find(key, f.relativePath);
    });
}

QString fetchMissing(const QList<MissingLibrary> &missing, const VendorVersions &versions, LibraryStore &store,
                     const AuthenticodeVerifier &verifier, Http &http, const LibraryDownloader::Progress &progress)
{
    const auto fetch = [&](const VendorRelease &release) -> QString {
        if (stored(store, release.name, release.version))
            return {};
        return fetchRelease(release, store, verifier, http, officialSources(), progress).error;
    };
    for (const MissingLibrary &m : missing) {
        const auto lead = versions.find(m.name, m.version);
        if (!lead)
            return u"%1 %2 isn't a release in the vendor's repository"_s.arg(describeLibrary(m.name, std::nullopt),
                                                                             m.version.toString());
        if (QString error = fetch(*lead); !error.isEmpty())
            return error;
        for (const QString &follower : m.followers) {
            const auto alongside = versions.releaseAlongside(follower, *lead);
            if (!alongside)
                return u"no %1 was released alongside %2 %3"_s.arg(follower, m.name, m.version.toString());
            if (QString error = fetch(*alongside); !error.isEmpty())
                return error;
        }
    }
    return {};
}

} // namespace ssu
