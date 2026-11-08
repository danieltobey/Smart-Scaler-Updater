#pragma once

#include "GameChoices.h"
#include "LibrarySources.h"
#include "Version.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace ssu {

class AuthenticodeVerifier;
class Http;
class LibraryRecords;
class LibraryStore;
class Originals;
class VendorVersions;
struct ScannedGame;

// A file a choice needs that isn't in the library store yet (spec 06 V3):
// the version list's download step fetches it, then the choice is applied again.
// The download fetches `name` at `version` and, from the same release, the
// files in `followers` (paired files, V1).
struct MissingLibrary {
    QString name;    // catalogue name of the selector's lead file
    Version version; // the lead's version
    QStringList followers;
    bool operator==(const MissingLibrary &) const = default;
};

struct ApplyResult {
    enum Status {
        Done,          // the game's files match the choice (nothing to do counts)
        Waiting,       // the launcher is installing or updating the game: saved for later
        NeedsDownload, // see `missing`
        Failed,        // see `error`; files already changed stay changed, the rest untouched
    };
    Status status = Done;
    QList<MissingLibrary> missing;
    QString error;
    int changed = 0; // files written or restored
    // One per file changed (spec 07 U10): "nvngx_dlss.dll 310.2.0 → 310.9.1",
    // "nvngx_dlss.dll 310.9.1 (development build) → 310.9.1",
    // "nvngx_dlss.dll 310.9.1 → 310.7.128 (original)". Each is also logged,
    // with the file's path in the game folder in place of its name.
    QStringList changes = {};
};

// Puts a game's version choices into its folder (spec 06 V3, V8, V11): for each
// file of a selector, in every library folder of the game, the newest stored
// version (Latest), the locked one (Specific) or the kept original (Original).
// Files that only work together follow the selector's lead file (V1): a set's
// members, and XeSS's XeLL, come from the same release as the lead.
// Writes only through GameWriter.
class ChoiceApplier {
public:
    ChoiceApplier(LibraryStore &store, Originals &originals, GameChoices &choices, LibraryRecords *records);

    // The vendors' release lists, to pair files that aren't fetched as a set
    // (XeSS's XeLL with its frame generation, V1). Without them, paired files
    // match by the release they were stored from.
    void setVendorVersions(const VendorVersions *versions) { m_versions = versions; }

    // Applies the game's current choice for one selector.
    ApplyResult apply(const ScannedGame &game, const QString &selector);
    // Every selector the game has.
    ApplyResult applyAll(const ScannedGame &game);

    // What apply() would change for the game's current choice, as in
    // ApplyResult::changes, without changing anything (spec 07 U10's "Upgrade
    // available"). Empty when nothing would change or a download is needed
    // first. Doesn't look at the install state. Cheap enough for the GUI
    // thread: decided from the scan's versions and sizes, the kept originals'
    // index and the store's index, without reading any file.
    QStringList wouldChange(const ScannedGame &game, const QString &selector) const;

    // V8: files a game update replaced become the new originals, and the
    // game's choices are applied again (silently: logged as info). Returns the
    // selectors re-applied. V8a: when a file SSU changed is back as the
    // original (a launcher put it back), every selector is set to Original
    // instead, the game is marked (GameChoices::filesPutBack) and an
    // Important line is logged.
    QStringList reapplyAfterGameUpdate(const ScannedGame &game);

    // V11: every selector of every game set to Original and applied. Games
    // that are busy wait. Returns the number of games changed.
    int restoreAllOriginals(const QList<ScannedGame> &games);

    // V10: versions the library store must keep (catalogue name -> versions):
    // those installed in the games and those games are locked to.
    QHash<QString, QSet<Version>> versionsInUse(const QList<ScannedGame> &games) const;

private:
    LibraryStore &m_store;
    Originals &m_originals;
    GameChoices &m_choices;
    LibraryRecords *m_records;
    const VendorVersions *m_versions = nullptr;
};

// Whether one of the game's upscaler files isn't its original (spec 07 U4's
// "already upgraded"; spec 06 V11's count): SSU changed one, or DLSS Updater
// replaced one SSU hasn't kept yet. From the scan and the index only: no file is read.
bool differsFromOriginals(const Originals &originals, const ScannedGame &game);

// Downloads what a choice is missing (V3): each lead release and the paired
// files that shipped alongside it, through spec 05's checks. Blocks. Returns
// an empty string, or why something couldn't be fetched. `progress` reports
// each file's download.
QString fetchMissing(const QList<MissingLibrary> &missing, const VendorVersions &versions, LibraryStore &store,
                     const AuthenticodeVerifier &verifier, Http &http,
                     const LibraryDownloader::Progress &progress = {});

} // namespace ssu
