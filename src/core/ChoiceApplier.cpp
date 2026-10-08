#include "ChoiceApplier.h"
#include "GameWriter.h"
#include "LibraryRecords.h"
#include "LibraryStore.h"
#include "Log.h"
#include "Originals.h"
#include "Scan.h"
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
    QList<const LibraryFile *> files;
    for (const LibraryFile &f : game.libraries.files) {
        if (f.entry && f.entry->selector == selector)
            files.append(&f);
    }
    if (files.isEmpty())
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

    const VersionChoice choice = m_choices.choice(key, selector);

    // Plan every file first, so a missing download changes nothing (V3).
    QList<Step> plan;
    QHash<QString, QList<const LibraryFile *>> byFolder;
    for (const LibraryFile *f : std::as_const(files))
        byFolder[f->folder()].append(f);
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
            if (const auto kept = m_originals.find(key, f->relativePath))
                return kept->absent ? std::nullopt : kept->version;
            return f->version;
        };
        // The game's launch version, which Original puts back (V6): as above,
        // but DLSS Updater's backup beside a file SSU never changed.
        const auto launchVersion = [&](const LibraryFile *f) -> std::optional<Version> {
            if (!m_originals.find(key, f->relativePath) && f->original && f->originalSource == DlssUpdaterSource)
                return f->original;
            return originalVersion(f);
        };

        std::optional<StoredLibrary> leadTarget;
        switch (choice.kind) {
        case VersionChoice::Original:
            break;
        case VersionChoice::Latest: {
            const auto newest = m_store.newest(fileName(*lead));
            const auto own = originalVersion(lead);
            // Never below what the game ships itself; an unknown version is never upgraded (spec 03 L3).
            if (newest && own && newest->version > *own)
                leadTarget = newest;
            break;
        }
        case VersionChoice::Specific:
            leadTarget = stored(m_store, fileName(*lead), choice.version);
            break;
        }
        plan.append({lead, leadTarget});
        MissingLibrary missing{fileName(*lead), choice.version, {}};
        bool leadMissing = choice.kind == VersionChoice::Specific && !leadTarget
                           && launchVersion(lead) != choice.version;

        for (const LibraryFile *f : std::as_const(folderFiles)) {
            if (f == lead)
                continue;
            std::optional<StoredLibrary> target;
            if (leadTarget) {
                target = storedFromRelease(m_store, fileName(*f), leadTarget->tag);
                if (!target && m_versions) {
                    if (const auto leadRelease = m_versions->find(fileName(*lead), leadTarget->version)) {
                        if (const auto alongside = m_versions->releaseAlongside(fileName(*f), *leadRelease))
                            target = stored(m_store, fileName(*f), alongside->version);
                    }
                }
                if (!target && choice.kind == VersionChoice::Latest) {
                    // Not in the lead's release: its own newest, if newer than the game's.
                    const auto newest = m_store.newest(fileName(*f));
                    const auto own = originalVersion(f);
                    if (newest && own && newest->version > *own)
                        target = newest;
                } else if (!target) {
                    missing.followers.append(fileName(*f));
                }
            } else if (leadMissing) {
                missing.followers.append(fileName(*f));
            }
            plan.append({f, target});
        }
        if (leadMissing || !missing.followers.isEmpty()) {
            missing.followers.removeDuplicates();
            if (!result.missing.contains(missing))
                result.missing.append(missing);
        }
    }
    if (!result.missing.isEmpty()) {
        result.status = ApplyResult::NeedsDownload;
        return result;
    }

    GameWriter writer(m_originals);
    for (const Step &step : std::as_const(plan)) {
        const QString path = root + u'/' + step.file->relativePath;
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
            qCInfo(lcLibraries).noquote() << u"%1: %2 → %3"_s.arg(step.file->relativePath,
                                                                  step.file->shortVersion(),
                                                                  step.file->entry->shortVersion(step.install->version));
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
            qCInfo(lcLibraries).noquote() << u"%1: original put back"_s.arg(step.file->relativePath);
        }
        ++result.changed;
    }
    m_choices.setWaiting(key, selector, false);
    return result;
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
    const LogScope scope(game.game.name, game.game.folder);
    for (const KeptOriginal &kept : m_originals.forGame(key)) {
        const QFileInfo info(root + u'/' + kept.relativePath);
        const qint64 size = info.isFile() ? info.size() : -1;
        const qint64 modified = info.isFile() ? modifiedMs(info.filePath()) : 0;
        if (!m_originals.changedByOthers(key, kept.relativePath, size, modified))
            continue;
        QString error;
        if (!m_originals.replace(key, root, kept.relativePath, &error)) {
            const LogScope important(LogScope::Important);
            qCWarning(lcLibraries).noquote() << u"Couldn't keep the updated %1: %2"_s.arg(kept.relativePath, error);
            continue;
        }
        qCInfo(lcLibraries).noquote() << u"%1 changed by a game update; it is now the original"_s.arg(kept.relativePath);
        for (const LibraryFile &f : game.libraries.files) {
            if (f.relativePath == kept.relativePath && f.entry && !f.entry->selector.isEmpty())
                selectors.insert(f.entry->selector);
        }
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
