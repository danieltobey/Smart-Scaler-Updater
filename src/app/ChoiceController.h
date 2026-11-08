#pragma once

#include "ChoiceApplier.h"
#include "GameChoices.h"
#include "LibrarySources.h"
#include "Originals.h"
#include "Scan.h"
#include "SelectorRows.h"
#include "VendorVersions.h"

#include <QHash>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QThread>
#include <functional>

namespace ssu {

class LibraryRecords;

// The game panel's version choices (spec 06 phase 2): builds each game's
// selector rows, and applies picks and Restore all on a worker thread. The
// window runs one task at a time: picks made while a scan or download runs
// wait in a queue until runQueued() (MainWindow calls it once the other task
// ends). Owns the per-game choices, the kept originals and the vendor release
// lists; reads the library store from disk for each job.
class ChoiceController : public QObject {
    Q_OBJECT
public:
    using HttpFactory = LibraryDownloader::HttpFactory;

    // `dataFolder` holds game-choices.json, originals/, vendor-versions.json,
    // game-folders.json and the library store (libraries/). `records` is the
    // scan's library records: only used while no scan runs. `http` defaults
    // to the network; tests pass recorded responses.
    ChoiceController(const QString &dataFolder, LibraryRecords *records, HttpFactory http = {},
                     QList<VendorSource> sources = officialSources(), QObject *parent = nullptr);
    ~ChoiceController() override;

    GameChoices &choices() { return m_choices; }
    Originals &originals() { return m_originals; }
    VendorVersions &vendorVersions() { return m_versions; }
    QString storeRoot() const { return m_storeRoot; }

    // The game panel's selectors for a game, in Catalogue::selectors() order (V1, V2).
    QList<SelectorRow> rows(const ScannedGame &game) const;

    // V3: saves the choice and queues applying it. Starts at once unless
    // `hold` (the window holds picks while another task runs); a held pick
    // starts with runQueued().
    void pick(const ScannedGame &game, const QString &selector, const VersionChoice &choice, bool hold = false);
    // V4, V5: saved at once.
    void setNote(const ScannedGame &game, const QString &selector, const Version &version, const QString &note);
    void setRating(const ScannedGame &game, const QString &selector, const Version &version, Rating rating);

    // V11: games whose files SSU changed (the confirmation's count).
    int gamesToRestore(const QList<ScannedGame> &games) const;
    // V11: every selector of every game set to Original, applied on the worker.
    void restoreAll(const QList<ScannedGame> &games, bool hold = false);

    // V10: what the library store's pruning must keep.
    QHash<QString, QSet<Version>> versionsInUse(const QList<ScannedGame> &games);

    // Runs after every scan, on the scan's thread, before the result is
    // saved (V8, V3, V9): game updates become the new originals and choices
    // are applied again, waiting choices of games now idle are applied, data
    // of uninstalled games is removed. Games whose files changed are scanned
    // again in `games`.
    void afterScan(QList<ScannedGame> &games, LibraryRecords &records);

    // Spec 04 W10: game keys and folders saved with a document-portal path
    // (folder-search games in an extra folder picked before the fix) get the
    // real path `toHost` gives. At start, before any scan or task.
    void translatePortalPaths(const std::function<QString(const QString &)> &toHost);

    // Runs `work` on the calling thread with the applier every task uses: the
    // library store as it is on disk now, these choices, originals and
    // release lists, and `records` (the scan's, or null to read only). For
    // spec 07's Upgrade games, which runs on its own thread, one task at a time.
    void withApplier(LibraryRecords *records, const std::function<void(ChoiceApplier &)> &work);
    // The game scanned again after SSU changed its files, keeping what the
    // scan found besides the libraries (spec 07: its anti-cheat files). Only
    // while no scan runs.
    ScannedGame rescan(const ScannedGame &game);

    bool isRunning() const { return m_thread != nullptr; }
    bool hasQueued() const;
    // Starts the queued jobs, unless already running.
    void runQueued();
    // Queued jobs act on these games (by folder): a scan ran since they were queued.
    void updateQueued(const QList<ScannedGame> &games);

Q_SIGNALS:
    void started();
    // Status line text while a job runs.
    void progress(const QString &text);
    // A game was scanned again after its files changed: new table row and panel.
    void gameUpdated(const ssu::ScannedGame &game);
    // A game's selector rows changed (busy, waiting, failed): refresh the panel.
    void rowsChanged(const QString &gameFolder);
    void finished();

private:
    struct Job {
        enum Kind { Pick, RestoreAll };
        Kind kind = Pick;
        ScannedGame game;          // Pick
        QString selector;          // Pick
        VersionChoice previous;    // Pick: put back if it fails
        QList<ScannedGame> games;  // RestoreAll
    };
    using SelectorKey = std::pair<QString, QString>; // game key, selector

    void runJob(const Job &job);
    // Fetches what a choice is missing, listing the vendor's releases first
    // if they aren't known yet. Empty, or why not.
    QString fetch(const QList<MissingLibrary> &missing, LibraryStore &store, Http &http);
    void rememberFolder(const Game &game);
    void loadFolders();
    void saveFolders() const;
    void setState(const SelectorKey &key, const QString &status, bool busy, const QString &folder);

    QString m_storeRoot;
    QString m_foldersPath;
    LibraryRecords *m_records;
    HttpFactory m_http;
    QList<VendorSource> m_sources;
    GameChoices m_choices;
    Originals m_originals;
    VendorVersions m_versions;

    mutable QMutex m_mutex; // guards the members below
    QList<Job> m_queue;
    struct State {
        QString status;
        bool busy = false;
    };
    QHash<SelectorKey, State> m_state;
    QHash<QString, QString> m_folders; // game key -> folder, for V9
    QPointer<QThread> m_thread;
};

} // namespace ssu
