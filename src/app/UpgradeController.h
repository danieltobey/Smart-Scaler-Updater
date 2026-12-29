#pragma once

#include "AntiCheat.h"
#include "GameUpgrader.h"
#include "GamesModel.h"
#include "Gpus.h"
#include "Scan.h"
#include "SelectorRows.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QThread>

namespace ssu {

class ChoiceController;
class LibraryRecords;

// Runs the Upgrade games task (spec 07 U1) off the GUI thread, with the same
// choices, kept originals, library store and records as the game panel's picks
// (ChoiceController), one task at a time: the window starts it only while no
// other task runs. Starting it is the user's permission (D13): Steam's process
// log is read only then (U6). Games whose files changed are scanned again and
// reported with gameUpdated(), as picks are.
class UpgradeController : public QObject {
    Q_OBJECT
public:
    // `home`: where Steam is looked for. `sysRoot`: where the graphics cards
    // are read (U5; tests pass a fake one). `antiCheatList`: the downloaded
    // AreWeAntiCheatYet list (U4.2); the shipped one is used when it doesn't load.
    UpgradeController(ChoiceController *choices, LibraryRecords *records, QString home, QString sysRoot,
                      QString antiCheatList, QObject *parent = nullptr);
    ~UpgradeController() override;

    // Upgrades the games with upscaler libraries. Does nothing if already running.
    void start(const QList<ScannedGame> &games);
    bool isRunning() const { return m_thread != nullptr; }

    // The graphics cards' vendors (U5): read at construction and again by
    // start() and readGpus().
    GpuVendors gpus() const { return m_gpus; }
    GpuVendors readGpus();
    // U4: the game's anti-cheats, from the folder check and the list
    // together, sorted; empty for none.
    QStringList antiCheats(const ScannedGame &game) const;
    // U10: the Status column's Upgrade games part of each game with libraries,
    // by folder. Waiting comes from the last run; the rest is worked out now,
    // with what the scan found (reads no game folder or launcher record).
    QHash<QString, UpgradeStatus> statuses(const QList<ScannedGame> &games);
    // U4: Upgrade games leaves the game alone for its anti-cheat (left on
    // Original). Reads no game folder.
    bool leftForAntiCheat(const ScannedGame &game);

Q_SIGNALS:
    void started();
    // After each game: "Upgrading games… 4 of 18".
    void progress(int done, int total);
    // A game was scanned again after its files changed: new table row and panel.
    void gameUpdated(const ssu::ScannedGame &game);
    void finished(const QList<ssu::GameUpgradeResult> &results);

private:
    ChoiceController *m_choices;
    LibraryRecords *m_records;
    QString m_home;
    QString m_sysRoot;
    QString m_listPath;
    AntiCheatList m_list;
    GpuVendors m_gpus;
    QSet<QString> m_waiting; // folders the last run found running
    QSet<QString> m_updating; // folders the last run found being installed or updated
    QSet<QString> m_busyAtRun; // the same, filled on the task's thread
    QPointer<QThread> m_thread;
    QList<GameUpgradeResult> m_results;
};

// U3a: every Steam game's launch options (app ID -> options), from each
// Steam install under `home`. Read only during a scan (D13).
QHash<QString, QString> readLaunchOptions(const QString &home);

// The game panel's notes under the selectors (U3a, U5): "Not upgraded: no
// NVIDIA graphics card" under DLSS's selectors on Latest, and what the game's
// launch options do to a selector. `launchOptions` is readLaunchOptions().
void addUpgradeNotes(QList<SelectorRow> &rows, const ScannedGame &game, const GpuVendors &gpus,
                     const QHash<QString, QString> &launchOptions);
QString noNvidiaText();

// Status line text while the task runs (U10): "Upgrading games… 4 of 18".
QString upgradeProgressText(int done, int total);

} // namespace ssu
