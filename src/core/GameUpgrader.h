#pragma once

#include "Gpus.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <functional>

namespace ssu {

class ChoiceApplier;
class GameChoices;
class Originals;
struct ScannedGame;

// What the Upgrade games task needs to know besides the games (spec 07).
// Filled by the caller, so the task itself reads nothing outside the games.
struct UpgradeContext {
    GpuVendors gpus;                // U5
    QSet<QString> steamRunning;     // U6: Steam app IDs of running games
    // U4: the game's anti-cheats (folder check and AreWeAntiCheatYet's list
    // together), empty for none.
    std::function<QStringList(const ScannedGame &)> antiCheats;
};

// One game's outcome of the task (spec 07 U10).
struct GameUpgradeResult {
    enum Outcome {
        UpToDate,         // nothing on Latest would change
        Upgraded,         // see `changes`
        SkippedAntiCheat, // U4: see `antiCheats`
        Waiting,          // U6: running (Steam) or being installed or updated
        Failed,           // see `error`; files already changed stay changed
    };
    Outcome outcome = UpToDate;
    QString gameKey;
    QString folder;
    // One per file changed: "nvngx_dlss.dll 310.2.0 → 310.9.1"; a
    // development build replaced reads "nvngx_dlss.dll 310.9.1 (development
    // build) → 310.9.1".
    QStringList changes;
    QStringList antiCheats;
    // U5: selectors left alone because no NVIDIA card is present.
    QStringList skippedSelectors;
    // U4: the game was already upgraded when its anti-cheat was first found,
    // so it keeps what the user set (otherwise it is left on Original).
    bool keptUpgrading = false;
    QString error;
};

// The Upgrade games task (spec 07 U1): every selector on Latest of every
// game, through ChoiceApplier (spec 06's safe write), except what U4-U6 skip.
// Locked versions and Original are never touched. Downloads nothing (U2).
// Logs per spec 07 U10: one info line per file changed with the game as
// source, each skip once per game and reason (remembered in GameChoices),
// failures as Important errors. Blocks; run it off the GUI thread.
class GameUpgrader {
public:
    GameUpgrader(ChoiceApplier &applier, GameChoices &choices, Originals &originals);

    GameUpgradeResult upgrade(const ScannedGame &game, const UpgradeContext &context);
    // Every game, `progress(done, total)` after each.
    QList<GameUpgradeResult> upgradeAll(const QList<ScannedGame> &games, const UpgradeContext &context,
                                        const std::function<void(int done, int total)> &progress = {});

    // True when running the task would change one of the game's files: the
    // Status column's "Upgrade available" (U10). Reads no file: decided from
    // the scan, GameChoices, the kept originals' index and the store's index,
    // so it may run on the GUI thread (ChoiceApplier::wouldChange).
    bool upgradeAvailable(const ScannedGame &game, const UpgradeContext &context) const;
    // True when the task leaves the game alone for its anti-cheat (U4): it
    // has one and no selector is on Latest, or it is found now and the game
    // isn't upgraded (the task will leave it on Original). The Status column's
    // "Skipped: anti-cheat". Reads only SSU's own data.
    bool skipsForAntiCheat(const ScannedGame &game, const UpgradeContext &context) const;
    // True when the game's launcher put back the files SSU changed (spec 06
    // V8a) and no selector is on Latest: the Status column's "Skipped:
    // launcher puts files back". Reads only GameChoices.
    bool skipsForFilesPutBack(const ScannedGame &game) const;

private:
    ChoiceApplier &m_applier;
    GameChoices &m_choices;
    Originals &m_originals;
};

// The status line after the task (U10): "Upgraded 9 games (21 files)",
// "All games are up to date".
QString upgradeSummaryText(const QList<GameUpgradeResult> &results);

} // namespace ssu
